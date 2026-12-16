/*
  IFPA — Campus Bragança | Projeto IoT: Cancela automática
  ESP32 + sensor ultrassônico HC-SR04 + servo motor + LED verde/vermelho + MQTT (HiveMQ público para bancada)

  Professor: Marcus Vinicius Brito
  Equipe: Nicolas Almeida, Dilvana, Emiliane e Jonilson

  O QUE ESTE FIRMWARE FAZ
  - Conecta ao Wi-Fi e ao HiveMQ público via MQTT TCP (1883). TLS opcional para broker privado.
  - Assina comandos OPEN/CLOSE/AUTO/MANUAL com ID e sessão.
  - Lê o HC-SR04 continuamente e publica a distância em cancela/sensor.
  - MODO AUTOMÁTICO (MAQUETE): abre por aproximação e fecha após 5 s consecutivos sem veículo.
  - MODO MANUAL: abre e fecha pelo app; o fechamento exige 5 s sem aproximação.
  - Publica estado da cancela, estado real dos LEDs, segurança, eventos e status do ESP32.
  - Toda a rede roda numa tarefa separada: se o Wi-Fi ou o MQTT caírem, o sensor, o servo e os
    LEDs continuam funcionando e a reconexão é tentada em segundo plano (com espera crescente).

  ATENÇÃO — SOMENTE MAQUETE DIDÁTICA DE BAIXA FORÇA E SUPERVISIONADA
  - O HC-SR04 não protege a zona de movimento; sem eco não prova ausência de pessoas.
  - Para simular a saída do veículo, aceita sem eco breve apenas após confirmação de presença
    nesta abertura. Se houver falha prolongada, reabre ou permanece aberta.
  - NÃO use este código em cancela real: feche apenas em maquete, sem mecanismo real,
    sem possibilidade de aprisionamento e com supervisão. Use broker privado e proteção
    independente validada por responsável técnico em qualquer equipamento real.
  - O servo não tem realimentação de posição: ABERTA/FECHADA é o ângulo comandado.

  BIBLIOTECAS (Arduino IDE -> Gerenciar Bibliotecas)
  - PubSubClient (Nick O'Leary)
  - ESP32Servo (Kevin Harrington / John K. Bennett)
  - ArduinoJson 7.x
  Placa: "ESP32 Dev Module" (pacote esp32 da Espressif, 2.x ou 3.x).

  SKETCH ÚNICO: configurações, validação de comandos e CA opcional já estão incorporadas.
  Preencha Wi-Fi e a senha do painel local. Não publique o sketch preenchido no GitHub.
*/

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ESP32Servo.h>
#include <time.h>
#include <Preferences.h>
#include <WebServer.h>
#include <Update.h>
#include <ArduinoJson.h>
#include <esp_random.h>
#include <stdint.h>
#include <string.h>
// =====================================================================================
// CONFIGURAÇÕES DA EQUIPE — edite Wi-Fi e painel local neste bloco.
// =====================================================================================
// Preencha somente no computador da equipe. Não publique este sketch com senhas reais.
#define WIFI_SSID "SUA_REDE_WIFI_2_4_GHZ"
#define WIFI_PASSWORD "SUA_SENHA_WIFI"

// HiveMQ público: apenas bancada didática, sem mecanismo real.
#define MQTT_USE_TLS 0
#define MQTT_BROKER_HOST "broker.hivemq.com"
#define MQTT_BROKER_PORT 1883
#define MQTT_USER ""
#define MQTT_PASSWORD ""

// Acesso LOCAL ao painel e OTA (escolha senha forte e exclusiva).
#define WEB_USER "admin"
#define WEB_PASSWORD "TROQUE_POR_UMA_SENHA_FORTE"

// APENAS para demonstração com maquete de baixa força e supervisionada.
#define MAQUETE_FECHAMENTO 1
#define MAQUETE_SEM_ECO_LIBERA 1  // 0 exige distância válida >= limite de liberação.
#define AUTO_CLOSE_MS 5000UL     // 5 segundos consecutivos sem aproximação.

// =====================================================================================
// TIPOS E PROTÓTIPOS — antes de qualquer função (compatibilidade Arduino IDE).
// Evita a geração automática de protótipos antes da definição de GateState.
// =====================================================================================
struct OutMsg { char topic[100]; char payload[384]; bool retain; };
struct InMsg  { char payload[320]; uint32_t seq; };
enum GateState : uint8_t { G_CLOSED, G_OPENING, G_OPEN, G_CLOSING };
enum Mode : uint8_t { MODE_MANUAL = 0, MODE_AUTO = 1 };
struct DemoCloseTimer {
  bool counting = false;
  uint32_t since = 0;
  void reset() { counting = false; since = 0; }
  void update(bool eligible, uint32_t now) {
    if (!eligible) { reset(); return; }
    if (!counting) { counting = true; since = now; }
  }
  bool ready(uint32_t now, uint32_t interval) const {
    return counting && (uint32_t)(now - since) >= interval;
  }
};
struct CommandRecord {
  char id[41];
  char command[8];
  bool accepted;
  const char* reason;
};

inline bool validRequestId(const char* id);
inline bool validCommand(const char* c);
inline bool recentCommand(int64_t issued, int64_t now);
inline bool sameSession(const char* received,const char* expected);
static void formatSession(char* buf, size_t n, uint32_t seq);
static const char* gateName(GateState s);
static const char* gateNamePt(GateState s);
static int safetyCode();
static bool demoNear();
static bool demoClear(uint32_t now);
static bool demoCanClose(uint32_t now);
static bool startClosing(uint32_t now);
static bool mqttPublish(const char* topic, const char* payload, bool retain);
static void publishEvent(const char* name, const char* command = nullptr, const char* reason = nullptr);
static void publishGate();
static void publishMode();
static void publishLeds();
static void publishSafety();
static void publishSensor(uint32_t now);
static bool publishHeartbeat(uint32_t now);
static const char* mqttStateText(int rc);
static void onMqttMessage(char* topic, uint8_t* payload, unsigned int length);
static bool timeIsValid();
static void netTask(void*);
static float readDistanceOnce();
static void sensorStep(uint32_t now);
static void updateLeds();
static void setGate(GateState s);
static void startOpening();
static void gateStep(uint32_t now);
static void autoStep(uint32_t now);
static void sendResult(const CommandRecord& r, const char* session);
static void handleCommand(const char* payload,uint32_t seq);
static bool webAuth();
static void loadWebConfig();
static void setupWebPanel();
void setup();
void loop();

// =====================================================================================
// VALIDAÇÃO DE COMANDOS — incorporada ao sketch.
// =====================================================================================

inline bool validRequestId(const char* id) {
  if (!id) return false;
  const size_t n = strlen(id);
  if (n < 8 || n > 40) return false;
  for (size_t i=0;i<n;i++) {
    const char c=id[i];
    if (!((c>='0'&&c<='9')||(c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='-'||c=='_')) return false;
  }
  return true;
}
inline bool validCommand(const char* c) {
  return c && (!strcmp(c,"OPEN")||!strcmp(c,"CLOSE")||!strcmp(c,"AUTO")||!strcmp(c,"MANUAL"));
}
inline bool recentCommand(int64_t issued, int64_t now) {
  // Tempo de atividade da placa: independe do NTP e do relógio do navegador.
  return now>=0 && issued>=0 && issued>=now-30 && issued<=now+10;
}
inline bool sameSession(const char* received,const char* expected) {
  return received && expected && *received && !strcmp(received,expected);
}

// CA opcional para broker privado TLS. HiveMQ público de bancada não usa este bloco.
#if MQTT_USE_TLS
// Certificados raiz usados para VALIDAR o servidor EMQX Cloud (porta 8883).
// São certificados públicos (podem ficar no GitHub). Conteúdo conferido com o openssl:
//   DigiCert Global Root G2  SHA-256 = CB:3C:CB:B7:60:31:E5:E0:13:8F:8D:D3:9A:23:F9:DE:47:FF:C3:5E:43:C1:14:4C:EA:27:D4:6A:5A:B1:CB:5F
//   DigiCert Global Root CA  SHA-256 = 43:48:A0:E9:44:4C:78:CB:26:5E:05:8D:5E:89:44:B4:D8:4F:96:62:BD:26:DB:25:7F:89:34:A4:43:C7:01:61
// A documentação da EMQX cita as duas raízes (G2 para o broker público e Global Root CA para Serverless),
// por isso as duas são confiadas. Se preferir, troque pelo "CA certificate" baixado na página
// Overview do seu deployment no console da EMQX (arquivo emqxsl-ca.crt) colando o conteúdo abaixo.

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

#endif

#define FW_VERSION "2.4.0"

// =====================================================================================
//  CONFIGURAÇÃO  — confira os PINOS com a sua montagem física antes de gravar!
// =====================================================================================
// HiveMQ público para bancada. Não conecte o mecanismo real a broker público.
#ifndef MQTT_BROKER_HOST
#define MQTT_BROKER_HOST "broker.hivemq.com"
#endif
#ifndef MQTT_BROKER_PORT
#define MQTT_BROKER_PORT 1883
#endif
static const char* MQTT_HOST = MQTT_BROKER_HOST;
static const uint16_t MQTT_PORT = MQTT_BROKER_PORT;

// Pinos (GPIO). Ajuste TRIG/ECHO/SERVO para os pinos que você realmente usou.
static const int PIN_TRIG         = 14;   // HC-SR04 TRIG  (saída do ESP32)
static const int PIN_ECHO         = 27;   // HC-SR04 ECHO  (entrada; o HC-SR04 responde com 5 V -> use divisor de tensão para 3,3 V)
static const int PIN_SERVO        = 26;   // sinal do servo
static const int PIN_LED_VERDE    = 32;   // aceso = cancela ABERTA
static const int PIN_LED_VERMELHO = 33;   // aceso = cancela fechada / em movimento / desconhecida

// Servo
static int            ANGLE_CLOSED   = 90;   // conforme teste informado pelo usuario
static int            ANGLE_OPEN     = 0;    // conforme teste informado pelo usuario
static const int      SERVO_STEP_DEG = 1;    // graus por passo (movimento suave, sem travar o loop)
static const uint32_t SERVO_STEP_MS  = 15;   // intervalo entre passos

// Sensor HC-SR04
static const uint32_t SENSOR_PERIOD_MS   = 100;     // uma leitura a cada 100 ms
static const uint32_t ECHO_TIMEOUT_US    = 25000UL; // ~4,3 m; limita o bloqueio do pulseIn a 25 ms
static const float    MIN_VALID_CM       = 2.0f;
static const float    MAX_VALID_CM       = 400.0f;
static float          OBSTACLE_ON_CM     = 20.0f;   // <= 20 cm: carro/obstáculo PRESENTE (ajuste à sua maquete)
static float          OBSTACLE_OFF_CM    = 25.0f;   // >= 25 cm: livre (histerese contra oscilação)

// Modo automático
static uint32_t       AUTO_DETECT_MS      = 400;    // presença contínua por 0,4 s antes de abrir
static const uint32_t SENSOR_FAULT_MS    = 10000;   // sem nenhum eco válido por 10 s => falha do sensor

// Publicação (economia de mensagens)
static const uint32_t SENSOR_PUB_MAX_MS  = 2000;    // publica a distância pelo menos a cada 2 s
static const uint32_t SENSOR_PUB_MIN_MS  = 250;     // e no máximo a cada 250 ms
static const float    SENSOR_PUB_DELTA   = 2.0f;    // ...ou quando variar >= 2 cm
static const uint32_t HEARTBEAT_MS       = 5000;   // status do ESP32 e snapshot a cada 5 s
static const uint32_t SERIAL_REPORT_MS   = 1000;    // linha de resumo no monitor serial

// Rede
static const uint32_t WIFI_RETRY_MS      = 20000;   // reinicia a tentativa de Wi-Fi se ficar desconectado
static const uint32_t MQTT_BACKOFF_MIN   = 5000;    // espera entre tentativas MQTT: 5 s, 10 s, 20 s ... até 60 s
static const uint32_t MQTT_BACKOFF_MAX   = 60000;
static const uint16_t MQTT_KEEPALIVE_S   = 30;


// =====================================================================================
//  TÓPICOS (iguais aos de js/config.js do dashboard)
// =====================================================================================
#define TOPIC_BASE "ifpa/braganca/info25/cancela-nicolas831"
static const char* T_COMMAND = TOPIC_BASE "/comando";
static const char* T_SENSOR  = TOPIC_BASE "/sensor";
static const char* T_GREEN   = TOPIC_BASE "/led_verde/estado";
static const char* T_RED     = TOPIC_BASE "/led_vermelho/estado";
static const char* T_GATE    = TOPIC_BASE "/estado";
static const char* T_ESP     = TOPIC_BASE "/esp32/status";
static const char* T_EVENTS  = TOPIC_BASE "/eventos";
static const char* T_SAFETY  = TOPIC_BASE "/seguranca/estado";
static const char* T_MODE    = TOPIC_BASE "/modo";

// =====================================================================================
//  Fila entre a tarefa de rede e o loop principal
// =====================================================================================

static QueueHandle_t g_qOut = nullptr;   // loop -> rede (publicações)
static QueueHandle_t g_qIn  = nullptr;   // rede -> loop (comandos recebidos)

static volatile bool     g_wifiUp        = false;
static volatile bool     g_mqttConnected = false;
static volatile uint32_t g_connectSeq    = 0;   // incrementa a cada (re)conexão MQTT
static volatile uint32_t g_dropped       = 0;

static char g_clientId[40];
static char g_bootId[17];
static void formatSession(char* buf, size_t n, uint32_t seq) {
  snprintf(buf,n,"%s-%08lX",g_bootId,(unsigned long)seq);
}

// =====================================================================================
//  Estado da cancela / sensor
// =====================================================================================

static Preferences g_prefs;
static WebServer g_web(80);
static Mode     g_mode = MODE_AUTO;
static int      g_pubMode = -1;
static bool     g_presence = false;
static uint32_t g_presenceStartMs = 0;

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
static bool     g_rawNear = false;
static float    g_rawDistance = -1.0f;
static bool     g_allNoEcho = false;
static bool     g_seenNearCycle = false;
static DemoCloseTimer g_closeTimer;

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
static bool demoNear() {
  return g_rawNear || (g_distValid && g_obstacle);
}
static bool demoClear(uint32_t now) {
  if (!MAQUETE_FECHAMENTO || g_sensorFault || demoNear() ||
      (uint32_t)(now-g_lastSampleMs) > SENSOR_PERIOD_MS*4) return false;
  // Distância válida além da faixa de liberação (não basta uma leitura inválida).
  if (g_distValid && g_rawDistance >= OBSTACLE_OFF_CM && g_distance >= OBSTACLE_OFF_CM) return true;
  // Sem eco breve só simula retirada de um objeto numa maquete após presença confirmada.
  // Não constitui confirmação de segurança nem permite utilização numa cancela real.
  return MAQUETE_SEM_ECO_LIBERA && g_allNoEcho && g_seenNearCycle &&
         (uint32_t)(now-g_lastValidMs) < SENSOR_FAULT_MS;
}
static bool demoCanClose(uint32_t now) {
  return g_gate == G_OPEN && demoClear(now) && g_closeTimer.ready(now,AUTO_CLOSE_MS);
}
static int safetyCode() {
  if (!MAQUETE_FECHAMENTO) return 3; // desconhecido, como na versão anterior
  if (g_sensorFault) return 4;       // eco ausente por período prolongado
  if (demoNear()) return 0;
  if (demoCanClose(millis())) return 2;
  return 1;                         // maquete: aguardando intervalo / movimento
}

// =====================================================================================
//  Publicação (apenas coloca na fila; a tarefa de rede envia)
// =====================================================================================
static bool mqttPublish(const char* topic, const char* payload, bool retain) {
  if (!g_mqttConnected || !g_qOut || strlen(topic)>=sizeof(OutMsg::topic) || strlen(payload)>=sizeof(OutMsg::payload)) return false;
  OutMsg m;
  strlcpy(m.topic, topic, sizeof(m.topic));
  strlcpy(m.payload, payload, sizeof(m.payload));
  m.retain = retain;
  if (xQueueSend(g_qOut, &m, 0) != pdTRUE) { g_dropped++; return false; }
  return true;
}

static void publishEvent(const char* name, const char* command, const char* reason) {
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
  // Não anunciar proteção física certificada: trata-se da lógica de uma maquete.
  const int code = safetyCode();
  const char* state = code==0?"obstacle":code==1?"demo_wait":code==2?"demo_ready":code==4?"fault":"unknown";
  const char* detail = code==0?"Aproximacao detectada":code==1?"Maquete: aguarde cinco segundos sem aproximacao":code==2?"Maquete: intervalo de cinco segundos concluido":code==4?"Sem eco prolongado; movimento de fechamento bloqueado":"Protecao fisica nao confirmada";
  char b[320];
  snprintf(b,sizeof(b),"{\"state\":\"%s\",\"demo_mode\":%s,\"sensor_installed\":false,\"obstacle\":%s,\"close_permitted\":%s,\"detail\":\"%s\"}",
           state,MAQUETE_FECHAMENTO?"true":"false",code==0?"true":(code==2?"false":"null"),code==2?"true":"false",detail);
  if (mqttPublish(T_SAFETY,b,true)) g_pubSafety=code;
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

static bool publishHeartbeat(uint32_t now) {
  char ip[20], session[32], b[256];
  strlcpy(ip, WiFi.localIP().toString().c_str(), sizeof(ip));
  formatSession(session,sizeof(session),g_connectSeq);
  snprintf(b, sizeof(b), "{\"online\":true,\"ip\":\"%s\",\"rssi\":%d,\"uptime_s\":%lu,\"fw\":\"%s\",\"session\":\"%s\"}",
           ip, (int)WiFi.RSSI(), (unsigned long)(now / 1000), FW_VERSION, session);
  if (!mqttPublish(T_ESP,b,true)) return false;
  g_lastHeartbeatMs=now;
  return true;
}

// =====================================================================================
//  Tarefa de rede: Wi-Fi + NTP + MQTT/TLS. Nunca bloqueia o loop principal.
// =====================================================================================
#if MQTT_USE_TLS
static WiFiClientSecure g_transport;
#else
static WiFiClient g_transport;
#endif
static PubSubClient g_mqtt(g_transport);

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
    case 5:  return "NAO AUTORIZADO (verifique usuario/ACL do broker)";
    default: return "erro desconhecido";
  }
}

static void onMqttMessage(char* topic, uint8_t* payload, unsigned int length) {
  if (strcmp(topic,T_COMMAND)!=0 || !g_mqttConnected || !g_qIn) return;
  InMsg m = {};
  if (length==0 || length>=sizeof(m.payload) || memchr(payload,0,length)) {
    Serial.println("[MQTT] Payload invalido ou muito grande."); return;
  }
  memcpy(m.payload,payload,length);
  m.payload[length]='\0';
  m.seq=g_connectSeq;
  Serial.printf("[MQTT] Comando recebido em %s\n",topic);
  if (xQueueSend(g_qIn,&m,0)!=pdTRUE) Serial.println("[MQTT] Fila de comandos cheia.");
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

#if MQTT_USE_TLS
  g_transport.setCACert(EMQX_CA_CERT);
  g_transport.setHandshakeTimeout(8);
#endif
  g_mqtt.setServer(MQTT_HOST, MQTT_PORT);
  g_mqtt.setCallback(onMqttMessage);
  g_mqtt.setKeepAlive(MQTT_KEEPALIVE_S);
  g_mqtt.setSocketTimeout(5);
  if (!g_mqtt.setBufferSize(768)) { Serial.println("[MQTT] Memoria insuficiente."); vTaskDelete(nullptr); return; }

  for (;;) {
    const uint32_t now = millis();
    const bool wifiOk = (WiFi.status() == WL_CONNECTED);

    // ---- Wi-Fi ----
    if (wifiOk && !wasWifi) {
      Serial.printf("[WIFI] Wi-Fi conectado. IP: %s | RSSI: %d dBm\n", WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
      g_wifiUp = true;
      if (MQTT_USE_TLS && !ntpStarted) {
        configTime(0, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
        ntpStarted = true;
        Serial.println("[NTP] Sincronizando horario (necessario para validar o certificado TLS)...");
      }
    } else if (!wifiOk && wasWifi) {
      Serial.println("[WIFI] ERRO: Wi-Fi desconectado. Tentando reconectar...");
      g_wifiUp = false;
      g_mqttConnected = false;
      g_transport.stop();             // encerra sem DISCONNECT para permitir Last Will do broker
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
#if !MQTT_USE_TLS
      const bool timeOk=true; // HiveMQ TCP: não depende de NTP.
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
        if (g_mqtt.loop()) {
          OutMsg m;
          // Limitar drenagem por ciclo para continuar atendendo o keepalive.
          for (unsigned i=0;i<16 && xQueueReceive(g_qOut,&m,0)==pdTRUE;i++) {
            if (!g_mqtt.publish(m.topic,m.payload,m.retain)) {
              Serial.printf("[MQTT] Falha ao publicar em %s\n",m.topic);
              g_transport.stop(); break; // conexão seguinte republica snapshot
            }
          }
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
          Serial.printf("[MQTT] Conectando a %s:%u (%s)...\n",MQTT_HOST,(unsigned)MQTT_PORT,MQTT_USE_TLS?"TLS":"TCP");
          const bool ok = MQTT_USER[0] ?
            g_mqtt.connect(g_clientId,MQTT_USER,MQTT_PASSWORD,T_ESP,1,true,"{\"online\":false}") :
            g_mqtt.connect(g_clientId,T_ESP,1,true,"{\"online\":false}");
          if (ok) {
            Serial.println("[MQTT] MQTT conectado.");
            backoff = MQTT_BACKOFF_MIN;
            if (g_mqtt.subscribe(T_COMMAND,1)) {
              g_connectSeq++;
              g_mqttConnected=true;
              Serial.printf("[MQTT] Solicitei assinatura QoS 1 em %s\n",T_COMMAND);
            } else {
              Serial.printf("[MQTT] ERRO ao solicitar assinatura em %s\n",T_COMMAND);
              g_transport.stop(); nextMqttAttempt=millis()+MQTT_BACKOFF_MIN;
            }
          } else {
            const int rc = g_mqtt.state();
            char tls[100] = "";
#if MQTT_USE_TLS
            g_transport.lastError(tls,sizeof(tls));
#endif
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
  if (cm < MIN_VALID_CM) return -2; // eco próximo demais: não equivale a área livre
  if (cm > MAX_VALID_CM) return -3; // retorno fora da faixa: não equivale a ausência de eco
  return cm;
}

static void sensorStep(uint32_t now) {
  if (now - g_lastSampleMs < SENSOR_PERIOD_MS) return;
  g_lastSampleMs = now;

  g_rawDistance = readDistanceOnce();
  g_rawNear = (g_rawDistance == -2.0f) || (g_rawDistance > 0 && g_rawDistance <= OBSTACLE_ON_CM);
  g_win[g_winIdx] = g_rawDistance;
  g_winIdx = (g_winIdx + 1) % 3;
  g_allNoEcho = g_win[0] == -1.0f && g_win[1] == -1.0f && g_win[2] == -1.0f;
  if (g_gate != G_CLOSED && g_rawDistance > 0 && g_rawDistance <= OBSTACLE_ON_CM) g_seenNearCycle = true;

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
  if (s == G_CLOSED) { g_seenNearCycle=false; g_closeTimer.reset(); }
  if (s == G_OPEN) g_closeTimer.reset();
  Serial.printf("[CANCELA] Estado atual: %s (angulo %d)\n", gateNamePt(s), g_angle);
  updateLeds();
  publishGate();
}

static void startOpening() {
  if (g_distValid && g_obstacle) g_seenNearCycle=true;
  g_closeTimer.reset();
  g_target=ANGLE_OPEN; setGate(G_OPENING);
}
static bool startClosing(uint32_t now) {
  if (!demoCanClose(now)) return false;
  g_closeTimer.reset();
  g_target=ANGLE_CLOSED; setGate(G_CLOSING);
  return true;
}

static void gateStep(uint32_t now) {
  if (g_gate != G_OPENING && g_gate != G_CLOSING) return;

  if (g_gate == G_CLOSING && !demoClear(now)) { // reação da maquete, não proteção certificada
    Serial.println("[CANCELA] Obstaculo/falha durante o fechamento: parando e reabrindo.");
    publishEvent("close_aborted", "CLOSE", g_sensorFault ? "sensor_fault" : (demoNear() ? "obstacle" : "reading_uncertain"));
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
//  Modo automatico — abertura por aproximacao, fechamento da maquete apos 5 s
// =====================================================================================
static void autoStep(uint32_t now) {
  const bool near = demoNear();
  if (near) {
    if (!g_presence) { g_presence=true; g_presenceStartMs=now; }
  } else g_presence=false;

  // Em ambos os modos, a contagem começa apenas com a cancela totalmente aberta.
  // Qualquer nova aproximação ou leitura incerta reinicia os cinco segundos.
  g_closeTimer.update(g_gate==G_OPEN && demoClear(now),now);
  if (g_mode != MODE_AUTO || g_sensorFault) return;

  if (g_presence && (uint32_t)(now-g_presenceStartMs)>=AUTO_DETECT_MS &&
      (g_gate==G_CLOSED || g_gate==G_CLOSING)) {
    Serial.println("[AUTO] Veiculo detectado: abrindo a cancela.");
    publishEvent("auto_open",nullptr,"vehicle_approach_detected");
    startOpening();
  } else if (g_gate == G_OPEN && demoCanClose(now)) {
    if (startClosing(now)) {
      Serial.println("[AUTO] Cinco segundos sem aproximacao: fechando a maquete.");
      publishEvent("auto_close","CLOSE","clear_5_seconds");
    }
  }
}

// =====================================================================================
//  Comandos MQTT
// =====================================================================================
// Comando JSON com identificador, sessão MQTT e prazo de validade.
static CommandRecord resultCache[8]={};
static uint8_t resultIndex=0;
static uint32_t resultSeq=0;

static void sendResult(const CommandRecord& r, const char* session) {
  JsonDocument doc;
  doc["event"]=r.accepted?"command_accepted":"command_rejected";
  doc["command"]=r.command;
  doc["request_id"]=r.id;
  doc["session"]=session;
  doc["reason"]=r.reason;
  char b[320];
  serializeJson(doc,b,sizeof(b));
  mqttPublish(T_EVENTS,b,false);
}
static void handleCommand(const char* payload,uint32_t seq) {
  if (!g_mqttConnected || seq!=g_connectSeq) return;
  JsonDocument doc;
  if (deserializeJson(doc,payload) || !doc.is<JsonObject>() ||
      !doc["command"].is<const char*>() || !doc["request_id"].is<const char*>() ||
      !doc["session"].is<const char*>() || !doc["issued_uptime_s"].is<int64_t>()) {
    Serial.println("[CMD] JSON sem campos obrigatorios (atualize o site)."); return;
  }
  const char* cmd=doc["command"].as<const char*>();
  const char* id=doc["request_id"].as<const char*>();
  const char* received=doc["session"].as<const char*>();
  char session[32];
  formatSession(session,sizeof(session),seq);
  if (!validRequestId(id) || !validCommand(cmd) || !sameSession(received,session)) {
    Serial.println("[CMD] Comando invalido ou de sessao anterior."); return;
  }
  if (resultSeq!=seq) { memset(resultCache,0,sizeof(resultCache)); resultIndex=0; resultSeq=seq; }
  for (const auto& r:resultCache) {
    if (r.id[0] && !strcmp(r.id,id)) {
      if (!strcmp(r.command,cmd)) sendResult(r,session);
      return;
    }
  }
  CommandRecord r={};
  strlcpy(r.id,id,sizeof(r.id));strlcpy(r.command,cmd,sizeof(r.command));
  r.accepted=false;r.reason="command_expired";
  if (!recentCommand(doc["issued_uptime_s"].as<int64_t>(),(int64_t)(millis()/1000UL))) {
    Serial.println("[CMD] Comando expirado ou tempo de atividade incorreto.");
  } else if (!strcmp(cmd,"CLOSE")) {
    if (g_gate==G_CLOSED) { r.accepted=true; r.reason="already_closed"; }
    else if (startClosing(millis())) { r.accepted=true; r.reason="demo_close_requested"; }
    else r.reason="demo_wait_5_seconds_or_obstacle";
    publishGate(); publishSafety();
  } else if (!strcmp(cmd,"OPEN")) {
    if (g_gate!=G_OPEN && g_gate!=G_OPENING) startOpening();
    publishGate();
    r.accepted=true;r.reason="opening_requested";
  } else {
    const Mode wanted=cmd[0]=='A'?MODE_AUTO:MODE_MANUAL;
    if (g_mode==wanted || g_prefs.putUChar("mode",(uint8_t)wanted)==sizeof(uint8_t)) {
      g_mode=wanted;publishMode();r.accepted=true;r.reason="mode_applied";
    } else r.reason="persist_failed";
  }
  resultCache[resultIndex]=r;resultIndex=(resultIndex+1)%8;
  sendResult(r,session);
  Serial.printf("[CMD] %s: %s (%s)\n",cmd,r.accepted?"aceito":"recusado",r.reason);
}

// =====================================================================================
//  PAINEL WEB LOCAL + CONFIGURACAO PERSISTENTE + OTA
//  A edicao altera parametros armazenados na NVS. Codigo C++ novo ainda precisa
//  ser compilado para .bin; o upload OTA evita o cabo USB, nao a compilacao.
// =====================================================================================
static bool webAuth() {
  if (g_web.authenticate(WEB_USER, WEB_PASSWORD)) return true;
  g_web.requestAuthentication();
  return false;
}

static const char WEB_PAGE[] PROGMEM = R"HTML(
<!doctype html><html lang="pt-BR"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><meta name="theme-color" content="#10151f"><title>Painel ESP32 | IFPA</title>
<style>
:root{color-scheme:dark;font-family:Inter,system-ui,Arial}*{box-sizing:border-box}body{margin:0;background:#0b1018;color:#eef3fa}.wrap{max-width:900px;margin:auto;padding:24px}.head,.card{background:#151d29;border:1px solid #283548;border-radius:16px;padding:20px;margin-bottom:16px}.head{display:flex;justify-content:space-between;gap:16px;align-items:center}.tag{color:#ff625c;font-size:12px;font-weight:800;letter-spacing:1.5px}h1{margin:5px 0;font-size:26px}h2{font-size:17px;margin:0 0 16px}.muted,small{color:#9eacbf}.grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:12px}label{display:block;font-size:13px;color:#b8c5d6}input{width:100%;margin-top:7px;background:#0d1420;color:#fff;border:1px solid #34445b;border-radius:9px;padding:12px;font-size:16px}button{border:0;border-radius:9px;padding:12px 16px;font-weight:800;cursor:pointer;background:#e5231b;color:#fff}.secondary{background:#29384b}.actions{display:flex;gap:10px;flex-wrap:wrap;margin-top:16px}.status{padding:10px;border-radius:9px;background:#0d1420;margin-top:12px;word-break:break-word}input[type=file]{padding:9px}.note{font-size:13px;line-height:1.5;color:#aebbd0}.wide{grid-column:1/-1}@media(max-width:600px){.grid{grid-template-columns:1fr}.head{display:block}.wrap{padding:13px}}
</style></head><body><main class="wrap"><header class="head"><div><div class="tag">IFPA · PROJETO IoT</div><h1>Painel de gerenciamento ESP32</h1><div class="muted">Configuração local · OTA · Cancela automática</div></div><button class="secondary" onclick="loadConfig()">Atualizar</button></header>
<section class="card"><h2>Estado do dispositivo</h2><div id="device" class="status">Carregando...</div></section>
<section class="card"><h2>Configurações editáveis sem recompilar</h2><p class="note">Esses valores são gravados na memória do ESP32 e aplicados imediatamente. Alterar parâmetros não modifica o código-fonte C++.</p><form id="cfg"><div class="grid">
<label>Distância para detectar (cm)<input name="on" type="number" min="5" max="100" step="1" required></label>
<label>Distância para liberar detecção (cm)<input name="off" type="number" min="6" max="120" step="1" required></label>
<label>Tempo de confirmação da presença (ms)<input name="detect" type="number" min="100" max="5000" step="50" required></label>
<label>Ângulo da cancela fechada<input name="closed" type="number" min="0" max="180" required></label>
<label>Ângulo da cancela aberta<input name="opened" type="number" min="0" max="180" required></label>
</div><div class="actions"><button type="submit">Salvar configurações</button><button type="button" class="secondary" onclick="loadConfig()">Descartar alterações</button></div></form><div id="cfgMsg" class="status">—</div></section>
<section class="card"><h2>Atualização de firmware OTA (.bin)</h2><p class="note">Compile o sketch no Arduino IDE para gerar o arquivo .bin uma vez. Depois, selecione esse arquivo aqui para atualizar o ESP32 pela rede Wi-Fi, sem cabo USB. O dispositivo reiniciará ao concluir.</p><form id="ota"><input type="file" name="firmware" accept=".bin,application/octet-stream" required><div class="actions"><button type="submit">Enviar firmware OTA</button></div></form><div id="otaMsg" class="status">Aguardando arquivo.</div></section>
<p class="note">Acesso protegido por autenticação HTTP. Mantenha o ESP32 em uma rede confiável. Fechamento de demonstração após cinco segundos sem aproximação. Não use este firmware em mecanismo real.</p></main>
<script>
async function loadConfig(){try{let r=await fetch('/api/config');if(!r.ok)throw Error('HTTP '+r.status);let d=await r.json();for(let [k,v] of Object.entries(d))document.querySelector(`[name="${k}"]`).value=v;document.getElementById('device').textContent=`IP: ${d.ip} · Firmware: ${d.fw} · Wi-Fi: conectado`; }catch(e){document.getElementById('device').textContent='Não foi possível ler as configurações: '+e}}
document.getElementById('cfg').addEventListener('submit',async e=>{e.preventDefault();let f=new FormData(e.target),q=new URLSearchParams(f);let m=document.getElementById('cfgMsg');try{let r=await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:q});let t=await r.text();if(!r.ok)throw Error(t);m.textContent='Configurações salvas no ESP32.';loadConfig()}catch(x){m.textContent='Erro: '+x}});
document.getElementById('ota').addEventListener('submit',async e=>{e.preventDefault();let file=e.target.firmware.files[0];if(!file)return;let m=document.getElementById('otaMsg');if(!confirm('Atualizar o firmware e reiniciar o ESP32?'))return;let fd=new FormData();fd.append('firmware',file);m.textContent='Enviando '+file.name+'... não desligue o ESP32.';try{let r=await fetch('/update',{method:'POST',body:fd});let t=await r.text();m.textContent=r.ok?t:'Falha: '+t}catch(x){m.textContent='Conexão interrompida: '+x+'. Verifique o ESP32.'}});loadConfig();
</script></body></html>
)HTML";

static void loadWebConfig() {
  OBSTACLE_ON_CM = g_prefs.getFloat("distOn", 20.0f);
  OBSTACLE_OFF_CM = g_prefs.getFloat("distOff", 25.0f);
  AUTO_DETECT_MS = g_prefs.getUInt("detectMs", 400);
  ANGLE_CLOSED = g_prefs.getInt("aClosed", 90);
  ANGLE_OPEN = g_prefs.getInt("aOpen", 0);
  if (OBSTACLE_OFF_CM <= OBSTACLE_ON_CM) OBSTACLE_OFF_CM = OBSTACLE_ON_CM + 5.0f;
}

static void setupWebPanel() {
  g_web.on("/", HTTP_GET, [](){ if(!webAuth()) return; g_web.send_P(200,"text/html; charset=utf-8",WEB_PAGE); });
  g_web.on("/api/config", HTTP_GET, [](){
    if(!webAuth()) return;
    char json[240];
    snprintf(json,sizeof(json),"{\"on\":%.0f,\"off\":%.0f,\"detect\":%lu,\"closed\":%d,\"opened\":%d,\"ip\":\"%s\",\"fw\":\"%s\"}",OBSTACLE_ON_CM,OBSTACLE_OFF_CM,(unsigned long)AUTO_DETECT_MS,ANGLE_CLOSED,ANGLE_OPEN,WiFi.localIP().toString().c_str(),FW_VERSION);
    g_web.send(200,"application/json",json);
  });
  g_web.on("/api/config", HTTP_POST, [](){
    if(!webAuth()) return;
    if(!g_web.hasArg("on")||!g_web.hasArg("off")||!g_web.hasArg("detect")||!g_web.hasArg("closed")||!g_web.hasArg("opened")){g_web.send(400,"text/plain","Parametros ausentes");return;}
    float on=g_web.arg("on").toFloat(), off=g_web.arg("off").toFloat();
    uint32_t detect=(uint32_t)g_web.arg("detect").toInt(); int closed=g_web.arg("closed").toInt(), opened=g_web.arg("opened").toInt();
    if(on<5||on>100||off<=on||off>120||detect<100||detect>5000||closed<0||closed>180||opened<0||opened>180||closed==opened){g_web.send(400,"text/plain","Valores fora dos limites ou inconsistentes");return;}
    OBSTACLE_ON_CM=on; OBSTACLE_OFF_CM=off; AUTO_DETECT_MS=detect; ANGLE_CLOSED=closed; ANGLE_OPEN=opened;
    g_prefs.putFloat("distOn",on);g_prefs.putFloat("distOff",off);g_prefs.putUInt("detectMs",detect);g_prefs.putInt("aClosed",closed);g_prefs.putInt("aOpen",opened);
    g_web.send(200,"text/plain","OK");
  });
  g_web.on("/update", HTTP_POST, [](){
    if(!webAuth()) return;
    bool ok=!Update.hasError();
    g_web.send(ok?200:500,"text/plain",ok?"Atualizacao concluida. Reiniciando...":"Falha na atualizacao OTA.");
    if(ok){delay(700);ESP.restart();}
  }, [](){
    if(!webAuth()) return;
    HTTPUpload& upload=g_web.upload();
    if(upload.status==UPLOAD_FILE_START){Serial.printf("[OTA] Recebendo: %s\n",upload.filename.c_str());if(!Update.begin(UPDATE_SIZE_UNKNOWN))Update.printError(Serial);}
    else if(upload.status==UPLOAD_FILE_WRITE){if(Update.write(upload.buf,upload.currentSize)!=upload.currentSize)Update.printError(Serial);}
    else if(upload.status==UPLOAD_FILE_END){if(Update.end(true))Serial.printf("[OTA] Atualizacao recebida: %u bytes\n",upload.totalSize);else Update.printError(Serial);}
    else if(upload.status==UPLOAD_FILE_ABORTED){Update.abort();Serial.println("[OTA] Envio cancelado.");}
  });
  g_web.begin();
  Serial.println("[WEB] Painel ESP32 ativo na porta 80 (autenticacao HTTP habilitada).");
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
  // A posicao inicial sera aplicada apos carregar os parametros salvos na NVS.

  snprintf(g_clientId, sizeof(g_clientId), "ifpa-esp32-%012llX", (unsigned long long)ESP.getEfuseMac());
  Serial.printf("[MQTT] Client ID do ESP32: %s\n", g_clientId);

  snprintf(g_bootId,sizeof(g_bootId),"%08lX%08lX",(unsigned long)esp_random(),(unsigned long)esp_random());
  g_prefs.begin("cancela", false);
  loadWebConfig();
  g_angle = ANGLE_CLOSED; g_target = ANGLE_CLOSED; g_servo.write(g_angle);
  Serial.printf("[CANCELA] Estado inicial assumido: FECHADA (angulo %d)\n", ANGLE_CLOSED);
  g_mode = (g_prefs.getUChar("mode", (uint8_t)MODE_AUTO) == (uint8_t)MODE_MANUAL) ? MODE_MANUAL : MODE_AUTO;
  Serial.printf("[MODO] Modo atual: %s (salvo na memoria)\n", g_mode == MODE_AUTO ? "AUTOMATICO" : "MANUAL");

  g_qOut = xQueueCreate(32, sizeof(OutMsg));
  g_qIn  = xQueueCreate(4, sizeof(InMsg));
  g_lastValidMs = millis();

  if (!g_qOut || !g_qIn || xTaskCreate(netTask,"net",12288,nullptr,1,nullptr)!=pdPASS) Serial.println("[MQTT] Falha ao criar filas/tarefa de rede.");
  setupWebPanel();   // Wi-Fi + MQTT em segundo plano
}

void loop() {
  g_web.handleClient();
  const uint32_t now = millis();

  sensorStep(now);

  InMsg in;
  while (g_qIn && xQueueReceive(g_qIn,&in,0)==pdTRUE) handleCommand(in.payload,in.seq);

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
    // Heartbeat antes do snapshot: o site identifica a sessão antes dos estados.
    if (now - g_lastHeartbeatMs >= HEARTBEAT_MS && publishHeartbeat(now)) {
      g_pubGate=g_pubGreen=g_pubRed=g_pubSafety=g_pubMode=-1;
    }
    if (g_pubGate != (int)g_gate) publishGate();
    if (g_pubMode != (int)g_mode) publishMode();
    publishLeds();
    if (g_pubSafety != safetyCode()) publishSafety();

    const uint32_t since = now - g_lastSensorPubMs;
    const bool validChanged = g_pubValid != (g_distValid ? 1 : 0);
    const bool moved = g_distValid && fabsf(g_distance - g_pubDist) >= SENSOR_PUB_DELTA;
    if (since >= SENSOR_PUB_MAX_MS || validChanged || (moved && since >= SENSOR_PUB_MIN_MS)) publishSensor(now);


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
