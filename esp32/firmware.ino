/*
  IFPA - Projeto IoT: telemetria didática para cancela automática
  Professor: Marcus Vinicius Brito
  Equipe: Nicolas Almeida, Dilvana, Emiliane e Jonilson

  ATENÇÃO:
  Este exemplo NÃO aciona motor, relé ou mecanismo de cancela.
  A integração do atuador exige projeto e validação de segurança próprios.
*/
#include <WiFi.h>
#include <PubSubClient.h>

const char* WIFI_SSID = "COLOQUE_SUA_REDE";
const char* WIFI_PASSWORD = "COLOQUE_SUA_SENHA";
const char* MQTT_HOST = "broker.exemplo.com";
const uint16_t MQTT_PORT = 1883; // MQTT TCP no ESP32; ajuste ao broker
const char* MQTT_USER = "USUARIO";
const char* MQTT_PASSWORD = "SENHA";

const int PIN_SENSOR = 27;     // Exemplo: confirme a placa e o módulo
const int PIN_LED_VERDE = 18;  // Exemplo: ajuste ao circuito real
const int PIN_LED_VERMELHO = 19;

const char* T_COMMAND = "cancela/comando";
const char* T_SENSOR = "cancela/sensor";
const char* T_GREEN = "cancela/led_verde/estado";
const char* T_RED = "cancela/led_vermelho/estado";
const char* T_GATE = "cancela/estado";
const char* T_ESP = "esp32/status";
const char* T_EVENTS = "cancela/eventos";
const char* T_SAFETY = "cancela/seguranca/estado";

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);
unsigned long lastPublish = 0;
bool lastMotion = false;

void publishJson(const char* topic, const String& payload, bool retained = true) {
  if (mqtt.connected()) mqtt.publish(topic, payload.c_str(), retained);
}

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) delay(500);
}

void onMqttMessage(char* topic, byte* payload, unsigned int length) {
  String message;
  for (unsigned int i = 0; i < length; i++) message += (char)payload[i];

  if (String(topic) == T_COMMAND) {
    // O exemplo não possui sensor de presença/obstáculo nem atuador integrado.
    // Portanto, NENHUM comando movimenta a cancela neste firmware demonstrativo.
    const bool isClose = message.indexOf("CLOSE") >= 0 || message.indexOf("close") >= 0;
    if (isClose) {
      publishJson(T_EVENTS, "{\"event\":\"close_rejected\",\"reason\":\"safety_unknown\"}", false);
      publishJson(T_SAFETY, "{\"state\":\"unknown\",\"sensor_installed\":false,\"obstacle\":null,\"close_permitted\":false,\"detail\":\"Protecao fisica nao integrada\"}");
    } else {
      publishJson(T_EVENTS, "{\"event\":\"command_received\",\"actuator\":\"not_integrated\"}", false);
    }
    publishJson(T_GATE, "{\"state\":\"UNKNOWN\",\"reason\":\"actuator_not_integrated\"}");
  }
}

void connectMqtt() {
  while (!mqtt.connected()) {
    String clientId = "IFPA-ESP32-" + String((uint32_t)ESP.getEfuseMac(), HEX);
    bool ok;
    if (strlen(MQTT_USER) > 0) {
      ok = mqtt.connect(clientId.c_str(), MQTT_USER, MQTT_PASSWORD,
                        T_ESP, 1, true, "{\"online\":false}");
    } else {
      ok = mqtt.connect(clientId.c_str(), T_ESP, 1, true, "{\"online\":false}");
    }
    if (ok) {
      mqtt.publish(T_ESP, "{\"online\":true}", true);
      mqtt.subscribe(T_COMMAND);
      publishJson(T_GATE, "{\"state\":\"UNKNOWN\",\"reason\":\"actuator_not_integrated\"}");
      publishJson(T_SAFETY, "{\"state\":\"unknown\",\"sensor_installed\":false,\"obstacle\":null,\"close_permitted\":false,\"detail\":\"Sensor de protecao nao integrado\"}");
      publishJson(T_EVENTS, "{\"event\":\"esp32_connected\"}", false);
    } else {
      delay(3000);
    }
  }
}

void publishTelemetry() {
  bool motion = digitalRead(PIN_SENSOR) == HIGH;
  bool green = digitalRead(PIN_LED_VERDE) == HIGH;
  bool red = digitalRead(PIN_LED_VERMELHO) == HIGH;

  publishJson(T_SENSOR, String("{\"motion\":") + (motion ? "true}" : "false}"));
  publishJson(T_GREEN, String("{\"state\":") + (green ? "true}" : "false}"));
  publishJson(T_RED, String("{\"state\":") + (red ? "true}" : "false}"));

  if (motion != lastMotion) {
    publishJson(T_EVENTS, motion ? "{\"event\":\"motion_detected\"}" : "{\"event\":\"motion_cleared\"}", false);
    lastMotion = motion;
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_SENSOR, INPUT);
  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_LED_VERMELHO, OUTPUT);
  digitalWrite(PIN_LED_VERDE, LOW);
  digitalWrite(PIN_LED_VERMELHO, LOW);

  connectWiFi();
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMqttMessage);
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) connectWiFi();
  if (!mqtt.connected()) connectMqtt();
  mqtt.loop();

  if (millis() - lastPublish >= 1000) {
    lastPublish = millis();
    publishTelemetry();
  }
}
