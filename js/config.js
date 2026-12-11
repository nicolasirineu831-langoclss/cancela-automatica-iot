// Contrato de tópicos MQTT — deve ser IGUAL ao firmware (esp32/firmware/firmware.ino).
export const TOPICS = {
  command: "cancela/comando",
  gate: "cancela/estado",
  motion: "cancela/sensor",          // mantido o nome da chave por compatibilidade; carrega a distância do HC-SR04
  green: "cancela/led_verde/estado",
  red: "cancela/led_vermelho/estado",
  esp: "esp32/status",
  events: "cancela/eventos",
  safety: "cancela/seguranca/estado",
  mode: "cancela/modo"               // AUTO | MANUAL (ESP32 -> dashboard). O dashboard troca o modo enviando AUTO/MANUAL em cancela/comando
};
export const SUBSCRIPTIONS = [TOPICS.gate, TOPICS.motion, TOPICS.green, TOPICS.red, TOPICS.esp, TOPICS.events, TOPICS.safety, TOPICS.mode];

// Parâmetros do broker (NÃO são segredos). Usuário e senha NUNCA ficam neste arquivo.
export const BROKER_DEFAULTS = {
  host: "e5a11b91.aka.us-east-1.emqxsl.com",
  port: 8084,
  protocol: "wss",
  path: "/mqtt",
  clientId: "ifpa-dashboard-nicolas-01",
  keepalive: 60,
  qos: 0
};

// Tempos de validade dos dados (ms). Passado esse prazo o dashboard deixa de tratar o dado como "ao vivo".
export const TIMING = {
  espLiveMs: 25000,      // o firmware envia heartbeat a cada 10 s e leituras a cada ~2 s
  sensorFreshMs: 8000,   // o firmware publica a distância pelo menos a cada 2 s
  commandAckMs: 5000,    // tempo esperado para o ESP32 confirmar o recebimento de um comando
  watchdogMs: 1000
};

export const defaultState = () => ({
  gate: "Indisponível", gateRaw: null, gateAt: null,
  green: null, red: null, greenAt: null, redAt: null,
  esp: null, espInfo: null, lastLive: null,
  mode: null, modeAt: null,
  distance: null, distanceValid: null, sensorAt: null, sensorLiveAt: null,
  safety: {state:"unknown", obstacle:null, sensorInstalled:false, closePermitted:false, detail:"Nenhum dispositivo de proteção confirmado"}
});
