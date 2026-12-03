export const TOPICS = {
  command: "cancela/comando",
  gate: "cancela/estado",
  motion: "cancela/sensor",
  green: "cancela/led_verde/estado",
  red: "cancela/led_vermelho/estado",
  esp: "esp32/status",
  events: "cancela/eventos",
  safety: "cancela/seguranca/estado"
};
export const SUBSCRIPTIONS = [TOPICS.gate, TOPICS.motion, TOPICS.green, TOPICS.red, TOPICS.esp, TOPICS.events, TOPICS.safety];
export const defaultState = () => ({
  gate: "Indisponível", motion: "Desconhecido", green: null, red: null,
  esp: null, lastSeen: null, lastMotion: null,
  safety: {state:"unknown", obstacle:null, sensorInstalled:false, closePermitted:false, detail:"Nenhum dispositivo de proteção confirmado"}
});
