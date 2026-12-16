/*
  IFPA — Campus Bragança | Projeto IoT: Cancela automática
  ESP32 + sensor ultrassônico HC-SR04 + servo motor + LED verde/vermelho + MQTT com TLS (EMQX Cloud)

  Professor: Marcus Vinicius Brito
  Equipe: Nicolas Almeida, Dilvana, Emiliane e Jonilson

  O QUE ESTE FIRMWARE FAZ
  - Conecta ao Wi-Fi e ao broker EMQX por TLS (porta 8883) com validação do certificado.
  - Assina cancela/comando e executa OPEN / CLOSE (JSON {"command":"OPEN"} ou texto puro).
  - Lê o HC-SR04 continuamente e publica a distância em cancela/sensor.
  - MODO AUTOMATICO PARA MAQUETE: abre ao detectar aproximacao e fecha apos 3 s de area livre.
  - MODO MANUAL PARA MAQUETE: OPEN e CLOSE podem ser comandados pelo dashboard.
  - O fechamento exige leitura valida e ausencia de obstaculo no HC-SR04. Esta liberacao e
    somente para demonstracao em maquete; nao e protecao suficiente para uma cancela real.
  - AUTO / MANUAL e salvo na memoria do ESP32.
  - Publica estado da cancela, estado real dos LEDs, segurança, eventos e status do ESP32.
  - Toda a rede roda numa tarefa separada: se o Wi-Fi ou o MQTT caírem, o sensor, o servo e os
    LEDs continuam funcionando e a reconexão é tentada em segundo plano (com espera crescente).

  SEGURANÇA LOCAL (independente do dashboard)
  - ESTA LIBERACAO E SOMENTE PARA UMA MAQUETE PEQUENA, SEM PESSOAS NA AREA MOVEL.
  - Um HC-SR04 voltado para aproximacao nao protege toda a zona de movimento do braco.
    Nao use este firmware em cancela real. O servo nao tem realimentacao de posicao.

  BIBLIOTECAS (Arduino IDE -> Gerenciar Bibliotecas)
  - PubSubClient (Nick O'Leary)
  - ESP32Servo (Kevin Harrington / John K. Bennett)
  Placa: "ESP32 Dev Module" (pacote esp32 da Espressif, 2.x ou 3.x).

  ARQUIVO ÚNICO: firmware.ino. Preencha Wi-Fi e MQTT nos campos indicados abaixo.
  Não publique suas senhas em repositórios públicos.
*/

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ESP32Servo.h>
#include <time.h>
#include <Preferences.h>

// Preencha SSID e credenciais MQTT. Para Wi-Fi aberto, use WIFI_PASSWORD "".
#define WIFI_SSID      "NOME_DA_SUA_REDE_WIFI"
#define WIFI_PASSWORD  "SENHA_DO_WIFI"
#define MQTT_USER      "NICOLAS_ALMEIDA"
#define MQTT_PASSWORD  "SENHA_EMQX_DO_ESP32"

// Certificados raiz para validar o servidor EMQX Cloud (incorporados neste arquivo).
static const char EMQX_CA_CERT[] = R"EOF(
-----BEGIN CERTIFICATE-----
MIIDjjCCAnagAwIBAgIQAzrx5qcRqaC7KGSxHQn65TANBgkqhkiG9w0BAQsFADBh
MQswCQYDVQQGEwJVUzEVMBMGA1UEChMMRGlnaUNlcnQgSW5jMRkwFwYDVQQLExB3
d3cuZGlnaWNlcnQuY29tMSAwHgYDVQQDExdEaWdpQ2VydCBHbG9iYWwgUm9vdCBH
MjAeFw0xMzA4MDExMjAwMDBaFw0zODAxMTUxMjAwMDBaMGExCzAJBgNVBAYTAlVT
MRUwEwYDVQQKEwxEaWdpQ2VydCBJbmMxGTAXBgNVBAsTEHd3dy5kaWdpY2VydC5j
b20xIDAeBgNVBAMTF0RpZ2lDZXJ0IEdsb2JhbCBSb290IEcyMIIBIjANBgkqhkiG
9w0BAQEFAAOCAQ8AMIIBCgKCAQEAuzfNNNx7a8myaJCtSnX/RrohCgiN9RlUyfuI
2/Ou8jqJkTx65qsGGmvPrC3oXgkkRLpimn7Wo6h+4FR1IAWsULecYxpsMNzaHxmx
1x7e/dfgy5SDN67sH0NO3Xss0r0upS/kqbitOtSZpLYl6ZtrAGCSYP9PIUkY92eQ
q2EGnI/yuum06ZIya7XzV+hdG82MHauVBJVJ8zUtluNJbd134/tJS7SsVQepj5Wz
tCO7TG1F8PapspUwtP1MVYwnSlcUfIKdzXOS0xZKBgyMUNGPHgm+F6HmIcr9g+UQ
vIOlCsRnKPZzFBQ9RnbDhxSJITRNrw9FDKZJobq7nMWxM4MphQIDAQABo0IwQDAP
BgNVHRMBAf8EBTADAQH/MA4GA1UdDwEB/wQEAwIBhjAdBgNVHQ4EFgQUTiJUIBiV
5uNu5g/6+rkS7QYXjzkwDQYJKoZIhvcNAQELBQADggEBAGBnKJRvDkhj6zHd6mcY
1Yl9PMWLSn/pvtsrF9+wX3N3KjITOYFnQoQj8kVnNeyIv/iPsGEMNKSuIEyExtv4
NeF22d+mQrvHRAiGfzZ0JFrabA0UWTW98kndth/Jsw1HKj2ZL7tcu7XUIOGZX1NG
Fdtom/DzMNU+MeKNhJ7jitralj41E6Vf8PlwUHBHQRFXGU7Aj64GxJUTFy8bJZ91
8rGOmaFvE7FBcf6IKshPECBV1/MUReXgRPTqh5Uykw7+U0b6LJ3/iyK5S9kJRaTe
pLiaWN0bfVKfjllDiIGknibVb63dDcY3fe0Dkhvld1927jyNxF1WW6LZZm6zNTfl
MrY=
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIIDrzCCApegAwIBAgIQCDvgVpBCRrGhdWrJWZHHSjANBgkqhkiG9w0BAQUFADBh
MQswCQYDVQQGEwJVUzEVMBMGA1UEChMMRGlnaUNlcnQgSW5jMRkwFwYDVQQLExB3
d3cuZGlnaWNlcnQuY29tMSAwHgYDVQQDExdEaWdpQ2VydCBHbG9iYWwgUm9vdCBD
QTAeFw0wNjExMTAwMDAwMDBaFw0zMTExMTAwMDAwMDBaMGExCzAJBgNVBAYTAlVT
MRUwEwYDVQQKEwxEaWdpQ2VydCBJbmMxGTAXBgNVBAsTEHd3dy5kaWdpY2VydC5j
b20xIDAeBgNVBAMTF0RpZ2lDZXJ0IEdsb2JhbCBSb290IENBMIIBIjANBgkqhkiG
9w0BAQEFAAOCAQ8AMIIBCgKCAQEA4jvhEXLeqKTTo1eqUKKPC3eQyaKl7hLOllsB
CSDMAZOnTjC3U/dDxGkAV53ijSLdhwZAAIEJzs4bg7/fzTtxRuLWZscFs3YnFo97
nh6Vfe63SKMI2tavegw5BmV/Sl0fvBf4q77uKNd0f3p4mVmFaG5cIzJLv07A6Fpt
43C/dxC//AH2hdmoRBBYMql1GNXRor5H4idq9Joz+EkIYIvUX7Q6hL+hqkpMfT7P
T19sdl6gSzeRntwi5m3OFBqOasv+zbMUZBfHWymeMr/y7vrTC0LUq7dBMtoM1O/4
gdW7jVg/tRvoSSiicNoxBN33shbyTApOB6jtSj1etX+jkMOvJwIDAQABo2MwYTAO
BgNVHQ8BAf8EBAMCAYYwDwYDVR0TAQH/BAUwAwEB/zAdBgNVHQ4EFgQUA95QNVbR
TLtm8KPiGxvDl7I90VUwHwYDVR0jBBgwFoAUA95QNVbRTLtm8KPiGxvDl7I90VUw
DQYJKoZIhvcNAQEFBQADggEBAMucN6pIExIK+t1EnE9SsPTfrgT1eXkIoyQY/Esr
hMAtudXH/vTBH1jLuG2cenTnmCmrEbXjcKChzUyImZOMkXDiqw8cvpOp/2PV5Adg
06O/nVsJ8dWO41P0jmP6P6fbtGbfYmbW0W5BjfIttep3Sp+dWOIrWcBAI+0tKIJF
PnlUkiaY4IBIqDfv8NZ5YBberOgOzW6sRBc4L0na4UU+Krk2U886UAb3LujEV0ls
YSEY1QSteDwsOoBrp+uvFRTp2InBuThs4pFsiv9kuXclVzDAGySj4dzp30d8tbQk
CAUw7C29C79Fv1C5qfPrmAESrciIxpg0X40KPMbp1ZWVbd4=
-----END CERTIFICATE-----
)EOF";

#define FW_VERSION "2.2.0"

// =====================================================================================
//  CONFIGURAÇÃO  — confira os PINOS com a sua montagem física antes de gravar!
// =====================================================================================
// Broker EMQX (MQTT sobre TLS). O host vem do console da EMQX (página Overview).
static const char*    MQTT_HOST = "e5a11b91.aka.us-east-1.emqxsl.com";
static const uint16_t MQTT_PORT = 8883;

// Pinos (GPIO). Ajuste TRIG/ECHO/SERVO para os pinos que você realmente usou.
static const int PIN_TRIG         = 14;   // HC-SR04 TRIG  (saída do ESP32)
static const int PIN_ECHO         = 27;   // HC-SR04 ECHO  (entrada; o HC-SR04 responde com 5 V -> use divisor de tensão para 3,3 V)
static const int PIN_SERVO        = 26;   // sinal do servo
static const int PIN_LED_VERDE    = 32;   // aceso = cancela ABERTA
static const int PIN_LED_VERMELHO = 33;   // aceso = cancela fechada / em movimento / desconhecida

// Servo
static const int      ANGLE_CLOSED   = 90;   // conforme teste informado pelo usuario
static const int      ANGLE_OPEN     = 0;    // conforme teste informado pelo usuario
static const int      SERVO_STEP_DEG = 1;    // graus por passo (movimento suave, sem travar o loop)
static const uint32_t SERVO_STEP_MS  = 15;   // intervalo entre passos

// Sensor HC-SR04
static const uint32_t SENSOR_PERIOD_MS   = 100;     // uma leitura a cada 100 ms
static const uint32_t ECHO_TIMEOUT_US    = 25000UL; // ~4,3 m; limita o bloqueio do pulseIn a 25 ms
static const float    MIN_VALID_CM       = 2.0f;
static const float    MAX_VALID_CM       = 400.0f;
static const float    OBSTACLE_ON_CM     = 20.0f;   // <= 20 cm: carro/obstáculo PRESENTE (ajuste à sua maquete)
static const float    OBSTACLE_OFF_CM    = 25.0f;   // >= 25 cm: livre (histerese contra oscilação)

// Modo automático
static const uint32_t AUTO_DETECT_MS      = 400;    // presença contínua por 0,4 s antes de abrir
static const uint32_t AUTO_CLOSE_DELAY_MS = 3000;   // maquete: espera 3 s sem obstaculo antes de fechar
static const uint32_t SENSOR_FAULT_MS    = 10000;   // sem nenhum eco válido por 10 s => falha do sensor

// Publicação (economia de mensagens)
static const uint32_t SENSOR_PUB_MAX_MS  = 2000;    // publica a distância pelo menos a cada 2 s
static const uint32_t SENSOR_PUB_MIN_MS  = 250;     // e no máximo a cada 250 ms
static const float    SENSOR_PUB_DELTA   = 2.0f;    // ...ou quando variar >= 2 cm
static const uint32_t HEARTBEAT_MS       = 10000;   // status do ESP32 a cada 10 s
static const uint32_t SERIAL_REPORT_MS   = 1000;    // linha de resumo no monitor serial

// Rede
static const uint32_t WIFI_RETRY_MS      = 20000;   // reinicia a tentativa de Wi-Fi se ficar desconectado
static const uint32_t MQTT_BACKOFF_MIN   = 5000;    // espera entre tentativas MQTT: 5 s, 10 s, 20 s ... até 60 s
static const uint32_t MQTT_BACKOFF_MAX   = 60000;
static const uint16_t MQTT_KEEPALIVE_S   = 30;

// 0 = validação TLS normal (use sempre). 1 = SOMENTE para diagnóstico: aceita qualquer certificado.
#define TLS_INSECURE_DEBUG 0

// =====================================================================================
//  TÓPICOS (iguais aos de js/config.js do dashboard)
// =====================================================================================
static const char* T_COMMAND = "cancela/comando";
static const char* T_SENSOR  = "cancela/sensor";
static const char* T_GREEN   = "cancela/led_verde/estado";
static const char* T_RED     = "cancela/led_vermelho/estado";
static const char* T_GATE    = "cancela/estado";
static const char* T_ESP     = "esp32/status";
static const char* T_EVENTS  = "cancela/eventos";
static const char* T_SAFETY  = "cancela/seguranca/estado";
static const char* T_MODE    = "cancela/modo";

// =====================================================================================
//  Fila entre a tarefa de rede e o loop principal
// =====================================================================================
struct OutMsg { char topic[40]; char payload[200]; bool retain; };
struct InMsg  { char payload[160]; };

static QueueHandle_t g_qOut = nullptr;   // loop -> rede (publicações)
static QueueHandle_t g_qIn  = nullptr;   // rede -> loop (comandos recebidos)

static volatile bool     g_wifiUp        = false;
static volatile bool     g_mqttConnected = false;
static volatile uint32_t g_connectSeq    = 0;   // incrementa a cada (re)conexão MQTT
static volatile uint32_t g_dropped       = 0;

static char g_clientId[40];

// =====================================================================================
//  Estado da cancela / sensor
// =====================================================================================
enum GateState : uint8_t { G_CLOSED, G_OPENING, G_OPEN, G_CLOSING };

enum Mode : uint8_t { MODE_MANUAL = 0, MODE_AUTO = 1 };
static Preferences g_prefs;
static Mode     g_mode = MODE_AUTO;
static int      g_pubMode = -1;
static bool     g_presence = false;
static uint32_t g_presenceStartMs = 0;
static uint32_t g_clearStartMs = 0;
static bool g_clearTiming = false;

static Servo     g_servo;
static GateState g_gate       = G_CLOSED;
static int       g_angle      = ANGLE_CLOSED;
static int       g_target     = ANGLE_CLOSED;
static uint32_t  g_lastStepMs = 0;

static bool g_ledGreen = false;
static bool g_ledRed   = true;

static float    g_win[3]     = { -1, -1, -1 };
static uint8_t  g_winIdx     = 0;
static float    g_distance   = -1;       // distância filtrada (cm)
static bool     g_distValid  = false;
static uint32_t g_lastValidMs = 0;
static uint32_t g_lastSampleMs = 0;
static bool     g_obstacle   = false;
static bool     g_sensorFault = false;

// último valor entregue à fila de publicação (-1 = ainda não publicado)
static int      g_pubGate = -1, g_pubGreen = -1, g_pubRed = -1, g_pubSafety = -1;
static int      g_pubValid = -1;
static float    g_pubDist = -1000;
static uint32_t g_lastSensorPubMs = 0, g_lastHeartbeatMs = 0, g_lastSerialMs = 0;
static uint32_t g_seenConnectSeq = 0;

static const char* gateName(GateState s) {
  switch (s) { case G_CLOSED: return "CLOSED"; case G_OPENING: return "OPENING"; case G_OPEN: return "OPEN"; default: return "CLOSING"; }
}
static const char* gateNamePt(GateState s) {
  switch (s) { case G_CLOSED: return "FECHADA"; case G_OPENING: return "ABRINDO"; case G_OPEN: return "ABERTA"; default: return "FECHANDO"; }
}
static int safetyCode() { return 3; }   // 3 = desconhecida: HC-SR04 aponta para aproximacao, nao protege o curso da cancela

// =====================================================================================
//  Publicação (apenas coloca na fila; a tarefa de rede envia)
// =====================================================================================
static bool mqttPublish(const char* topic, const char* payload, bool retain) {
  if (!g_mqttConnected) return false;
  OutMsg m;
  strlcpy(m.topic, topic, sizeof(m.topic));
  strlcpy(m.payload, payload, sizeof(m.payload));
  m.retain = retain;
  if (xQueueSend(g_qOut, &m, 0) != pdTRUE) { g_dropped++; return false; }
  return true;
}

static void publishEvent(const char* name, const char* command = nullptr, const char* reason = nullptr) {
  char b[180];
  int n = snprintf(b, sizeof(b), "{\"event\":\"%s\"", name);
  if (command && n < (int)sizeof(b)) n += snprintf(b + n, sizeof(b) - n, ",\"command\":\"%s\"", command);
  if (reason && n < (int)sizeof(b))  n += snprintf(b + n, sizeof(b) - n, ",\"reason\":\"%s\"", reason);
  if (n < (int)sizeof(b)) snprintf(b + n, sizeof(b) - n, ",\"uptime_s\":%lu}", (unsigned long)(millis() / 1000));
  Serial.printf("[EVENTO] %s%s%s%s%s\n", name, command ? " comando=" : "", command ? command : "", reason ? " motivo=" : "", reason ? reason : "");
  mqttPublish(T_EVENTS, b, false);
}

static void publishGate() {
  char b[80];
  snprintf(b, sizeof(b), "{\"state\":\"%s\",\"angle\":%d}", gateName(g_gate), g_angle);
  if (mqttPublish(T_GATE, b, true)) g_pubGate = (int)g_gate;
}

static void publishMode() {
  char b[40];
  snprintf(b, sizeof(b), "{\"mode\":\"%s\"}", g_mode == MODE_AUTO ? "AUTO" : "MANUAL");
  if (mqttPublish(T_MODE, b, true)) g_pubMode = (int)g_mode;
}

static void publishLeds() {
  char b[32];
  if (g_pubGreen != (int)g_ledGreen) {
    snprintf(b, sizeof(b), "{\"state\":%s}", g_ledGreen ? "true" : "false");
    if (mqttPublish(T_GREEN, b, true)) g_pubGreen = (int)g_ledGreen;
  }
  if (g_pubRed != (int)g_ledRed) {
    snprintf(b, sizeof(b), "{\"state\":%s}", g_ledRed ? "true" : "false");
    if (mqttPublish(T_RED, b, true)) g_pubRed = (int)g_ledRed;
  }
}

static void publishSafety() {
  // Informacao explicita: fechamento habilitado apenas para a demonstracao da maquete.
  const char* b = "{\"state\":\"demo_only\",\"sensor_installed\":true,\"obstacle\":null,\"close_permitted\":true,\"demo_only\":true,\"detail\":\"Maquete: fechamento condicionado a leitura valida e ausencia de obstaculo; nao usar em cancela real\"}";
  if (mqttPublish(T_SAFETY, b, true)) g_pubSafety = safetyCode();
}

static void publishSensor(uint32_t now) {
  char b[64];
  if (g_distValid) snprintf(b, sizeof(b), "{\"distance_cm\":%.1f,\"valid\":true}", g_distance);
  else             snprintf(b, sizeof(b), "{\"distance_cm\":null,\"valid\":false}");
  if (mqttPublish(T_SENSOR, b, false)) {          // leitura ao vivo: nunca retida
    g_pubValid = g_distValid ? 1 : 0;
    g_pubDist = g_distValid ? g_distance : -1000;
    g_lastSensorPubMs = now;
  }
}

static void publishHeartbeat(uint32_t now) {
  char ip[20];
  strlcpy(ip, WiFi.localIP().toString().c_str(), sizeof(ip));
  char b[160];
  snprintf(b, sizeof(b), "{\"online\":true,\"ip\":\"%s\",\"rssi\":%d,\"uptime_s\":%lu,\"fw\":\"%s\"}",
           ip, (int)WiFi.RSSI(), (unsigned long)(now / 1000), FW_VERSION);
  if (mqttPublish(T_ESP, b, true)) g_lastHeartbeatMs = now;
}

// =====================================================================================
//  Tarefa de rede: Wi-Fi + NTP + MQTT/TLS. Nunca bloqueia o loop principal.
// =====================================================================================
static WiFiClientSecure g_secure;
static PubSubClient     g_mqtt(g_secure);

static const char* mqttStateText(int rc) {
  switch (rc) {
    case -4: return "tempo esgotado esperando resposta do broker";
    case -3: return "conexao perdida";
    case -2: return "falha ao abrir conexao TCP/TLS (host, porta, certificado ou horario)";
    case -1: return "desconectado";
    case 1:  return "protocolo recusado";
    case 2:  return "client ID recusado";
    case 3:  return "broker indisponivel";
    case 4:  return "usuario ou senha INVALIDOS";
    case 5:  return "NAO AUTORIZADO (verifique usuario/ACL no EMQX)";
    default: return "erro desconhecido";
  }
}

static void onMqttMessage(char* topic, uint8_t* payload, unsigned int length) {
  if (strcmp(topic, T_COMMAND) != 0) return;
  InMsg m;
  const size_t n = length < sizeof(m.payload) - 1 ? length : sizeof(m.payload) - 1;
  memcpy(m.payload, payload, n);
  m.payload[n] = '\0';
  Serial.printf("[MQTT] Mensagem recebida em %s: %s\n", topic, m.payload);
  xQueueSend(g_qIn, &m, 0);
}

static bool timeIsValid() { return time(nullptr) > 1700000000; }   // depois de nov/2023 = relógio sincronizado

static void netTask(void*) {
  bool wasWifi = false, ntpStarted = false, ntpWarned = false;
  uint32_t wifiLostAt = 0, nextMqttAttempt = 0, backoff = MQTT_BACKOFF_MIN, lastNtpLog = 0;

  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);
  Serial.printf("[WIFI] Conectando ao Wi-Fi \"%s\"...\n", WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  wifiLostAt = millis();

#if TLS_INSECURE_DEBUG
  g_secure.setInsecure();
  Serial.println("[AVISO] TLS_INSECURE_DEBUG=1: o certificado do servidor NAO esta sendo validado. Use apenas para diagnostico!");
#else
  g_secure.setCACert(EMQX_CA_CERT);
#endif
  g_secure.setHandshakeTimeout(8);
  g_secure.setTimeout(5);
  g_mqtt.setServer(MQTT_HOST, MQTT_PORT);
  g_mqtt.setCallback(onMqttMessage);
  g_mqtt.setKeepAlive(MQTT_KEEPALIVE_S);
  g_mqtt.setSocketTimeout(5);
  g_mqtt.setBufferSize(512);

  for (;;) {
    const uint32_t now = millis();
    const bool wifiOk = (WiFi.status() == WL_CONNECTED);

    // ---- Wi-Fi ----
    if (wifiOk && !wasWifi) {
      Serial.printf("[WIFI] Wi-Fi conectado. IP: %s | RSSI: %d dBm\n", WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
      g_wifiUp = true;
      if (!ntpStarted) {
        configTime(0, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
        ntpStarted = true;
        Serial.println("[NTP] Sincronizando horario (necessario para validar o certificado TLS)...");
      }
    } else if (!wifiOk && wasWifi) {
      Serial.println("[WIFI] ERRO: Wi-Fi desconectado. Tentando reconectar...");
      g_wifiUp = false;
      g_mqttConnected = false;
      g_mqtt.disconnect();          // derruba o socket antigo para reconectar do zero quando o Wi-Fi voltar
      g_secure.stop();
      wifiLostAt = now;
    }
    if (!wifiOk && (now - wifiLostAt) > WIFI_RETRY_MS) {
      Serial.println("[WIFI] Ainda sem Wi-Fi; reiniciando a tentativa de conexao...");
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
      wifiLostAt = now;
    }
    wasWifi = wifiOk;

    // ---- MQTT ----
    if (wifiOk) {
#if TLS_INSECURE_DEBUG
      const bool timeOk = true;
#else
      const bool timeOk = timeIsValid();
      if (!timeOk && (now - lastNtpLog) > 5000) {
        Serial.println("[NTP] Aguardando sincronizacao de horario...");
        lastNtpLog = now;
        ntpWarned = true;
      }
      if (timeOk && ntpWarned) { Serial.println("[NTP] Horario sincronizado."); ntpWarned = false; }
#endif
      if (g_mqtt.connected()) {
        g_mqtt.loop();
        OutMsg m;
        while (xQueueReceive(g_qOut, &m, 0) == pdTRUE) {
          if (!g_mqtt.publish(m.topic, m.payload, m.retain)) Serial.printf("[MQTT] Falha ao publicar em %s\n", m.topic);
        }
      } else {
        if (g_mqttConnected) {
          g_mqttConnected = false;
          Serial.printf("[MQTT] ERRO: conexao MQTT perdida (%s).\n", mqttStateText(g_mqtt.state()));
          nextMqttAttempt = now + MQTT_BACKOFF_MIN;
        }
        // descarta publicações antigas: o loop republica tudo ao reconectar
        OutMsg junk; while (xQueueReceive(g_qOut, &junk, 0) == pdTRUE) {}

        if (timeOk && (int32_t)(now - nextMqttAttempt) >= 0) {
          Serial.printf("[MQTT] Conectando ao MQTT %s:%u (TLS)...\n", MQTT_HOST, (unsigned)MQTT_PORT);
          const bool ok = g_mqtt.connect(g_clientId, MQTT_USER, MQTT_PASSWORD, T_ESP, 1, true, "{\"online\":false}");
          if (ok) {
            Serial.println("[MQTT] MQTT conectado.");
            backoff = MQTT_BACKOFF_MIN;
            if (g_mqtt.subscribe(T_COMMAND, 0)) Serial.printf("[MQTT] Inscrito no topico %s\n", T_COMMAND);
            else Serial.printf("[MQTT] ERRO: nao foi possivel assinar %s\n", T_COMMAND);
            g_connectSeq++;
            g_mqttConnected = true;
          } else {
            const int rc = g_mqtt.state();
            char tls[100] = "";
            g_secure.lastError(tls, sizeof(tls));
            Serial.printf("[MQTT] ERRO de conexao: rc=%d (%s)%s%s\n", rc, mqttStateText(rc), tls[0] ? " | TLS: " : "", tls);
            Serial.printf("[MQTT] Nova tentativa em %lu s.\n", (unsigned long)(backoff / 1000));
            nextMqttAttempt = millis() + backoff;
            backoff = backoff * 2 > MQTT_BACKOFF_MAX ? MQTT_BACKOFF_MAX : backoff * 2;
          }
        }
      }
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

// =====================================================================================
//  Sensor HC-SR04
// =====================================================================================
static float readDistanceOnce() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(4);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  const unsigned long us = pulseIn(PIN_ECHO, HIGH, ECHO_TIMEOUT_US);
  if (us == 0) return -1;                     // sem eco
  const float cm = us * 0.0343f / 2.0f;
  if (cm < MIN_VALID_CM || cm > MAX_VALID_CM) return -1;
  return cm;
}

static void sensorStep(uint32_t now) {
  if (now - g_lastSampleMs < SENSOR_PERIOD_MS) return;
  g_lastSampleMs = now;

  g_win[g_winIdx] = readDistanceOnce();
  g_winIdx = (g_winIdx + 1) % 3;

  float v[3]; int n = 0;
  for (int i = 0; i < 3; i++) if (g_win[i] > 0) v[n++] = g_win[i];
  if (n >= 2) {                                // mediana de 3 leituras (ou média de 2) contra ruído
    if (v[0] > v[1]) { float t = v[0]; v[0] = v[1]; v[1] = t; }
    if (n == 3) {
      if (v[1] > v[2]) { float t = v[1]; v[1] = v[2]; v[2] = t; }
      if (v[0] > v[1]) { float t = v[0]; v[0] = v[1]; v[1] = t; }
      g_distance = v[1];
    } else g_distance = (v[0] + v[1]) / 2.0f;
    g_distValid = true;
    g_lastValidMs = now;
    if (g_sensorFault) { g_sensorFault = false; Serial.println("[SENSOR] Leitura do HC-SR04 normalizada."); }
  } else {
    g_distValid = false;
    if (!g_sensorFault && (now - g_lastValidMs) >= SENSOR_FAULT_MS) {
      g_sensorFault = true;
      Serial.println("[SENSOR] ERRO: HC-SR04 sem eco ha 10 s (fora de alcance ou desconectado). Fechamento bloqueado.");
      publishEvent("sensor_fault", nullptr, "no_echo");
    }
  }

  if (g_distValid) {                           // histerese do obstáculo
    if (!g_obstacle && g_distance <= OBSTACLE_ON_CM) {
      g_obstacle = true;
      Serial.printf("[SENSOR] Obstaculo detectado a %.1f cm.\n", g_distance);
      publishEvent("obstacle_detected");
    } else if (g_obstacle && g_distance >= OBSTACLE_OFF_CM) {
      g_obstacle = false;
      Serial.printf("[SENSOR] Area livre (%.1f cm).\n", g_distance);
      publishEvent("obstacle_cleared");
    }
  }
}

// =====================================================================================
//  Cancela (servo) e LEDs
// =====================================================================================
static void updateLeds() {
  const bool green = (g_gate == G_OPEN);
  const bool red = !green;
  if (green != g_ledGreen || red != g_ledRed) {
    g_ledGreen = green; g_ledRed = red;
    digitalWrite(PIN_LED_VERDE, green ? HIGH : LOW);
    digitalWrite(PIN_LED_VERMELHO, red ? HIGH : LOW);
  }
}

static void setGate(GateState s) {
  if (g_gate == s) return;
  g_gate = s;
  Serial.printf("[CANCELA] Estado atual: %s (angulo %d)\n", gateNamePt(s), g_angle);
  updateLeds();
  publishGate();
}

static void startOpening() {
  g_target = ANGLE_OPEN;
  g_clearTiming = false;
  setGate(G_OPENING);
}

static void startClosing() {
  // Liberacao apenas para a maquete: sensor precisa estar valido e sem obstaculo.
  if (!g_distValid || g_sensorFault || g_obstacle) {
    Serial.println("[CANCELA] Fechamento bloqueado: sensor invalido ou obstaculo detectado.");
    publishEvent("close_rejected", "CLOSE", (!g_distValid || g_sensorFault) ? "sensor_invalid" : "obstacle");
    return;
  }
  if (g_gate == G_CLOSED || g_gate == G_CLOSING) return;
  g_target = ANGLE_CLOSED;
  setGate(G_CLOSING);
}

static void gateStep(uint32_t now) {
  if (g_gate != G_OPENING && g_gate != G_CLOSING) return;

  if (g_gate == G_CLOSING && (g_obstacle || g_sensorFault)) {      // proteção durante o fechamento
    Serial.println("[CANCELA] Obstaculo/falha durante o fechamento: parando e reabrindo.");
    publishEvent("close_aborted", "CLOSE", g_sensorFault ? "sensor_fault" : "obstacle");
    startOpening();
    return;
  }
  if (now - g_lastStepMs < SERVO_STEP_MS) return;
  g_lastStepMs = now;

  if (g_angle < g_target)      g_angle = (g_angle + SERVO_STEP_DEG > g_target) ? g_target : g_angle + SERVO_STEP_DEG;
  else if (g_angle > g_target) g_angle = (g_angle - SERVO_STEP_DEG < g_target) ? g_target : g_angle - SERVO_STEP_DEG;
  g_servo.write(g_angle);

  if (g_angle == g_target) setGate(g_gate == G_OPENING ? G_OPEN : G_CLOSED);
}

// =====================================================================================
//  Modo automatico de demonstracao: abre na aproximacao e fecha apos area livre
// =====================================================================================
static void autoStep(uint32_t now) {
  if (g_obstacle) {
    if (!g_presence) { g_presence = true; g_presenceStartMs = now; }
    g_clearTiming = false;
  } else {
    g_presence = false;
  }

  if (g_mode != MODE_AUTO || g_sensorFault || !g_distValid) {
    g_clearTiming = false;
    return;
  }

  // Presenca detectada: abre a maquete.
  if (g_presence && (now - g_presenceStartMs) >= AUTO_DETECT_MS &&
      (g_gate == G_CLOSED || g_gate == G_CLOSING)) {
    Serial.println("[AUTO] Presenca detectada: abrindo a cancela da maquete.");
    publishEvent("auto_open", nullptr, "vehicle_approach_detected");
    startOpening();
    return;
  }

  // Quando o sensor indicar area livre continuamente, fecha apos 3 segundos.
  if (!g_presence && g_gate == G_OPEN) {
    if (!g_clearTiming) {
      g_clearTiming = true;
      g_clearStartMs = now;
    } else if (now - g_clearStartMs >= AUTO_CLOSE_DELAY_MS) {
      Serial.println("[AUTO] Area livre por 3 s: fechando a cancela da maquete.");
      publishEvent("auto_close", nullptr, "sensor_clear_timeout");
      startClosing();
      g_clearTiming = false;
    }
  } else if (g_gate != G_OPEN) {
    g_clearTiming = false;
  }
}

// =====================================================================================
//  Comandos MQTT
// =====================================================================================
// Aceita {"command":"OPEN", ...} (formato do dashboard) ou o texto puro OPEN / CLOSE.
static bool parseCommand(const char* in, char* out, size_t outSize) {
  char buf[160];
  strlcpy(buf, in, sizeof(buf));
  const char* p = strstr(buf, "\"command\"");
  if (p) {
    p += 9;
    while (*p && *p != ':') p++;
    if (*p == ':') p++;
    while (*p == ' ' || *p == '\t') p++;
    if (*p != '"') return false;
    p++;
    size_t i = 0;
    while (*p && *p != '"' && i < outSize - 1) { out[i++] = (char)toupper((unsigned char)*p); p++; }
    out[i] = '\0';
    return i > 0;
  }
  p = buf;
  while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == '"') p++;
  if (*p == '{' || *p == '[') return false;     // JSON sem o campo "command": inválido
  size_t i = 0;
  while (*p && *p != '"' && *p != ' ' && *p != '\r' && *p != '\n' && i < outSize - 1) { out[i++] = (char)toupper((unsigned char)*p); p++; }
  out[i] = '\0';
  return i > 0;
}

static void handleCommand(const char* payload) {
  char cmd[16];
  if (!parseCommand(payload, cmd, sizeof(cmd))) {
    Serial.println("[CMD] Comando ignorado: payload vazio ou invalido.");
    publishEvent("command_invalid");
    return;
  }
  if (strcmp(cmd, "OPEN") == 0) {
    Serial.println("[CMD] Comando recebido: OPEN");
    publishEvent("command_received", "OPEN");
    if (g_gate == G_OPEN || g_gate == G_OPENING) { publishEvent("already_open", "OPEN"); publishGate(); }
    else startOpening();
  } else if (strcmp(cmd, "CLOSE") == 0) {
    Serial.println("[CMD] Comando recebido: CLOSE (demonstracao da maquete)");
    publishEvent("command_received", "CLOSE");
    if (!g_distValid || g_sensorFault || g_obstacle) {
      publishEvent("close_rejected", "CLOSE", (!g_distValid || g_sensorFault) ? "sensor_invalid" : "obstacle");
    } else if (g_gate == G_CLOSED || g_gate == G_CLOSING) {
      publishEvent("already_closed", "CLOSE");
      publishGate();
    } else {
      startClosing();
    }
  } else if (strcmp(cmd, "AUTO") == 0 || strcmp(cmd, "MANUAL") == 0) {
    const Mode wanted = (cmd[0] == 'A') ? MODE_AUTO : MODE_MANUAL;
    Serial.printf("[CMD] Comando recebido: %s\n", cmd);
    publishEvent("command_received", cmd);
    g_mode = wanted;
    g_prefs.putUChar("mode", (uint8_t)g_mode);
    Serial.printf("[MODO] Modo atual: %s\n", g_mode == MODE_AUTO ? "AUTOMATICO" : "MANUAL");
    publishMode();
  } else {
    Serial.println("[CMD] Comando desconhecido (esperado OPEN, CLOSE, AUTO ou MANUAL).");
    publishEvent("command_unknown");
  }
}

// =====================================================================================
//  setup / loop
// =====================================================================================
void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println();
  Serial.println("=== Iniciando sistema: Cancela IoT IFPA Braganca ===");
  Serial.printf("Firmware %s | HC-SR04 TRIG=%d ECHO=%d | Servo=%d | LED verde=%d vermelho=%d\n",
                FW_VERSION, PIN_TRIG, PIN_ECHO, PIN_SERVO, PIN_LED_VERDE, PIN_LED_VERMELHO);

  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_LED_VERMELHO, OUTPUT);
  digitalWrite(PIN_TRIG, LOW);
  digitalWrite(PIN_LED_VERDE, LOW);
  digitalWrite(PIN_LED_VERMELHO, HIGH);          // vermelho aceso: cancela fechada

  ESP32PWM::allocateTimer(0);
  g_servo.setPeriodHertz(50);
  g_servo.attach(PIN_SERVO, 500, 2400);
  g_servo.write(ANGLE_CLOSED);                   // posição inicial assumida: FECHADA
  Serial.printf("[CANCELA] Estado atual: FECHADA (posicao inicial assumida, angulo %d)\n", ANGLE_CLOSED);

  snprintf(g_clientId, sizeof(g_clientId), "ifpa-esp32-%012llX", (unsigned long long)ESP.getEfuseMac());
  Serial.printf("[MQTT] Client ID do ESP32: %s\n", g_clientId);

  g_prefs.begin("cancela", false);
  g_mode = (g_prefs.getUChar("mode", (uint8_t)MODE_AUTO) == (uint8_t)MODE_MANUAL) ? MODE_MANUAL : MODE_AUTO;
  Serial.printf("[MODO] Modo atual: %s (salvo na memoria)\n", g_mode == MODE_AUTO ? "AUTOMATICO" : "MANUAL");

  g_qOut = xQueueCreate(16, sizeof(OutMsg));
  g_qIn  = xQueueCreate(4, sizeof(InMsg));
  g_lastValidMs = millis();

  xTaskCreate(netTask, "net", 12288, nullptr, 1, nullptr);   // Wi-Fi + MQTT em segundo plano
}

void loop() {
  const uint32_t now = millis();

  sensorStep(now);

  InMsg in;
  while (xQueueReceive(g_qIn, &in, 0) == pdTRUE) handleCommand(in.payload);

  autoStep(now);
  gateStep(now);

  // Reconectou ao broker: invalida o que já foi publicado e reenvia tudo (estado, LEDs, segurança, sensor).
  if (g_connectSeq != g_seenConnectSeq) {
    g_seenConnectSeq = g_connectSeq;
    g_pubGate = g_pubGreen = g_pubRed = g_pubSafety = g_pubValid = g_pubMode = -1;
    g_lastHeartbeatMs = now - HEARTBEAT_MS;
    g_lastSensorPubMs = now - SENSOR_PUB_MAX_MS;
    publishEvent("esp32_connected");
  }

  if (g_mqttConnected) {
    if (g_pubGate != (int)g_gate) publishGate();
    if (g_pubMode != (int)g_mode) publishMode();
    publishLeds();
    if (g_pubSafety != safetyCode()) publishSafety();

    const uint32_t since = now - g_lastSensorPubMs;
    const bool validChanged = g_pubValid != (g_distValid ? 1 : 0);
    const bool moved = g_distValid && fabsf(g_distance - g_pubDist) >= SENSOR_PUB_DELTA;
    if (since >= SENSOR_PUB_MAX_MS || validChanged || (moved && since >= SENSOR_PUB_MIN_MS)) publishSensor(now);

    if (now - g_lastHeartbeatMs >= HEARTBEAT_MS) publishHeartbeat(now);
  }

  if (now - g_lastSerialMs >= SERIAL_REPORT_MS) {
    g_lastSerialMs = now;
    if (g_distValid) Serial.printf("[SENSOR] Distancia: %.1f cm | Obstaculo: %s", g_distance, g_obstacle ? "SIM" : "nao");
    else             Serial.printf("[SENSOR] Distancia: sem eco | Falha: %s", g_sensorFault ? "SIM" : "nao");
    Serial.printf(" | Modo: %s | Cancela: %s | LED verde: %s vermelho: %s | Wi-Fi: %s | MQTT: %s\n",
                  g_mode == MODE_AUTO ? "AUTO" : "MANUAL", gateNamePt(g_gate), g_ledGreen ? "on" : "off", g_ledRed ? "on" : "off",
                  g_wifiUp ? "ok" : "OFF", g_mqttConnected ? "ok" : "OFF");
  }

  delay(2);
}
