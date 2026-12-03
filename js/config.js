export const TOPICS = {
  command: "cancela/comando",
  gate: "cancela/estado",
  motion: "cancela/sensor",
  green: "cancela/led_verde/estado",
  red: "cancela/led_vermelho/estado",
  esp: "esp32/status",
  events: "cancela/eventos"
};
export const SUBSCRIPTIONS = [TOPICS.gate, TOPICS.motion, TOPICS.green, TOPICS.red, TOPICS.esp, TOPICS.events];
export const defaultState = () => ({gate:"Indisponível",motion:"Desconhecido",green:null,red:null,esp:false,lastSeen:null,lastMotion:null});
