// Funções puras de interpretação de payloads MQTT (sem acesso ao DOM, fáceis de testar).

export function parsePayload(raw) {
  const text = String(raw ?? "").trim();
  if (text === "") return "";
  try { return JSON.parse(text); } catch { return text; }
}

const isObj = v => v !== null && typeof v === "object" && !Array.isArray(v);
const pick = (data, keys) => {
  if (!isObj(data)) return data;
  for (const k of keys) if (data[k] !== undefined) return data[k];
  return undefined;
};

// Retorna true / false / null (null = valor ausente ou não reconhecido; nunca "inventa" false).
export function toBool(v) {
  if (typeof v === "boolean") return v;
  if (typeof v === "number") return v === 1 ? true : v === 0 ? false : null;
  if (typeof v !== "string") return null;
  const s = v.trim().toLowerCase();
  if (["1", "true", "on", "ligado", "ligada", "ativo", "yes", "sim", "online", "connected", "conectado"].includes(s)) return true;
  if (["0", "false", "off", "desligado", "desligada", "inativo", "no", "nao", "não", "offline", "disconnected", "desconectado"].includes(s)) return false;
  return null;
}

// Aceita: 23.4 | "23.4" | "23.4 cm" | {"distance_cm":23.4} | {"distance":23.4} | {"distancia":23.4} | {"valid":false}
export function parseDistance(data) {
  if (isObj(data)) {
    if (data.valid === false) return { valid: false, distance: null };
    const v = pick(data, ["distance_cm", "distanceCm", "distance", "distancia", "dist", "cm", "value"]);
    if (v === null) return { valid: false, distance: null };
    if (v === undefined) return null;
    return parseDistance(v);
  }
  if (typeof data === "number") return Number.isFinite(data) && data >= 0 ? { valid: true, distance: data } : { valid: false, distance: null };
  if (typeof data === "string") {
    const m = data.trim().replace(",", ".").match(/^(-?\d+(?:\.\d+)?)\s*(cm)?$/i);
    if (!m) return null;
    const n = Number(m[1]);
    return n >= 0 ? { valid: true, distance: n } : { valid: false, distance: null };
  }
  return null;
}

// Estados normalizados: OPEN, CLOSED, OPENING, CLOSING, UNKNOWN (+ rótulo em português).
export function parseGate(data) {
  const v = pick(data, ["state", "status", "estado"]);
  const s = String(v ?? "").trim().toLowerCase();
  const table = [
    [/^(opening|abrindo)$/, "OPENING", "Abrindo"],
    [/^(closing|fechando)$/, "CLOSING", "Fechando"],
    [/^(open|opened|aberta|aberto)$/, "OPEN", "Aberta"],
    [/^(closed|fechada|fechado)$/, "CLOSED", "Fechada"],
    [/^(moving|em movimento|mov)$/, "MOVING", "Em movimento"],
    [/^(stopped|parada|parado)$/, "STOPPED", "Parada"],
    [/^(error|fault|erro|falha)$/, "ERROR", "Em falha"]
  ];
  for (const [re, code, label] of table) if (re.test(s)) return { code, label };
  return { code: "UNKNOWN", label: "Indisponível" };
}

// LED: {"state":true} | {"state":"ON"} | {"on":1} | true | "1" ...
export function parseLed(data) {
  return toBool(pick(data, ["state", "on", "estado", "value"]));
}

// ESP32: {"online":true,...} | "online" | true | "1"
export function parseEspStatus(data) {
  const online = toBool(pick(data, ["online", "status", "state"]));
  const info = isObj(data) ? { ip: data.ip ?? null, rssi: data.rssi ?? null, uptime_s: data.uptime_s ?? null, fw: data.fw ?? null, session: typeof data.session === "string" && /^[A-Fa-f0-9-]{9,40}$/.test(data.session) ? data.session : null } : {};
  return { online, info };
}

export function parseSafety(data) {
  const d = isObj(data) ? data : { state: data };
  const rawState = String(d.state ?? d.status ?? "unknown").toLowerCase();
  const obstacle = d.obstacle === undefined || d.obstacle === null ? null : toBool(d.obstacle);
  const installed = toBool(d.sensor_installed ?? d.sensorInstalled ?? false) === true;
  const permitted = toBool(d.close_permitted ?? d.closePermitted ?? false) === true;
  const demoMode = d.demo_mode === true;
  let normalized = "unknown";
  if (obstacle === true || rawState.includes("obstacle") || rawState.includes("ocup")) normalized = "obstacle";
  else if (rawState.includes("fault") || rawState.includes("falha")) normalized = "fault";
  else if (demoMode && rawState === "demo_ready" && permitted && obstacle === false) normalized = "demo_ready";
  else if (demoMode && rawState === "demo_wait") normalized = "demo_wait";
  else if (rawState.includes("blocked") || rawState.includes("bloque")) normalized = "blocked";
  else if ((rawState.includes("free") || rawState.includes("livre")) && installed && permitted && obstacle === false) normalized = "free";
  const detail = String(d.detail ?? d.reason ?? (installed ? "Aguardando confirmação segura" : "Sensor de proteção não instalado ou não informado"));
  return { state: normalized, obstacle, sensorInstalled: installed, closePermitted: permitted, demoMode, detail };
}

// Modo de operação: {"mode":"AUTO"} | "MANUAL" | "automatico" ...  (null = não reconhecido)
export function parseMode(data) {
  const s = String(pick(data, ["mode", "modo", "state"]) ?? "").trim().toLowerCase();
  if (["auto", "automatico", "automático", "automatic"].includes(s)) return "AUTO";
  if (["manual"].includes(s)) return "MANUAL";
  return null;
}

export function parseEvent(data) {
  if (isObj(data)) {
    const name = String(data.event ?? JSON.stringify(data));
    const extra = [data.command && `comando ${data.command}`, data.reason && `motivo: ${data.reason}`, data.detail].filter(Boolean).join(" · ");
    return { name, command: data.command ? String(data.command).toUpperCase() : null, requestId: typeof data.request_id === "string" ? data.request_id : null, session: typeof data.session === "string" ? data.session : null, text: extra ? `${name} (${extra})` : name };
  }
  const name = String(data ?? "");
  return { name, command: null, text: name };
}

export function fmtAge(ms) {
  if (ms === null || ms === undefined || Number.isNaN(ms)) return "—";
  const s = Math.max(0, Math.round(ms / 1000));
  if (s < 60) return `há ${s}s`;
  const m = Math.floor(s / 60);
  if (m < 60) return `há ${m} min`;
  return `há ${Math.floor(m / 60)} h`;
}
