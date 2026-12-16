// Contrato de tópicos MQTT — deve ser IGUAL ao firmware (esp32/firmware/firmware.ino).
export const TOPIC_BASE = "ifpa/braganca/info25/cancela-nicolas831";
const topic = suffix => TOPIC_BASE + "/" + suffix;
export const TOPICS = {
  command: topic("comando"),
  gate: topic("estado"),
  motion: topic("sensor"),          // mantido o nome da chave por compatibilidade; carrega a distância do HC-SR04
  green: topic("led_verde/estado"),
  red: topic("led_vermelho/estado"),
  esp: topic("esp32/status"),
  events: topic("eventos"),
  safety: topic("seguranca/estado"),
  mode: topic("modo")               // AUTO | MANUAL (ESP32 -> dashboard). O dashboard troca o modo enviando AUTO/MANUAL em cancela/comando
};
export const SUBSCRIPTIONS = [TOPICS.gate, TOPICS.motion, TOPICS.green, TOPICS.red, TOPICS.esp, TOPICS.events, TOPICS.safety, TOPICS.mode];

// Parâmetros do broker (NÃO são segredos). Usuário e senha NUNCA ficam neste arquivo.
export const BROKER_DEFAULTS = {
  host: "broker.hivemq.com",
  port: 8884,
  protocol: "wss",
  path: "/mqtt",
  clientId: "ifpa-dashboard",
  keepalive: 60,
  qos: 1
};

// Tempos de validade dos dados (ms). Passado esse prazo o dashboard deixa de tratar o dado como "ao vivo".
export const TIMING = {
  espLiveMs: 25000,      // o firmware envia heartbeat a cada 5 s e leituras a cada ~2 s
  sensorFreshMs: 8000,   // o firmware publica a distância pelo menos a cada 2 s
  commandAckMs: 8000,    // tempo esperado para o ESP32 confirmar o recebimento de um comando
  watchdogMs: 1000
};

export const defaultState = () => ({
  gate: "Indisponível", gateRaw: null, gateAt: null,
  green: null, red: null, greenAt: null, redAt: null,
  esp: null, espInfo: null, espSession: null, lastLive: null,
  mode: null, modeAt: null,
  distance: null, distanceValid: null, sensorAt: null, sensorLiveAt: null,
  safety: {state:"unknown", obstacle:null, sensorInstalled:false, closePermitted:false, detail:"Nenhum dispositivo de proteção confirmado"}
});
