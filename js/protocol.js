// Validação e contrato de comandos. Nenhum estado visual confirma uma ação remota.
export const COMMANDS = ["OPEN", "CLOSE", "AUTO", "MANUAL"];
export function brokerURL(c, https) {
  const host = String(c.host || "").trim();
  const port = Number(c.port);
  const path = String(c.path || "/mqtt").trim();
  if (!["ws", "wss"].includes(c.protocol) || (https && c.protocol !== "wss"))
    throw Error("Selecione WSS para uma página HTTPS.");
  if (!/^[a-zA-Z0-9.-]+$/.test(host) || !Number.isInteger(port) || port < 1 || port > 65535)
    throw Error("Informe o host sem https:// e a porta WebSocket válida.");
  if (host.toLowerCase() === "broker.hivemq.com" && c.protocol === "wss" && port !== 8884) throw Error("HiveMQ público com WSS usa a porta 8884.");
  if (!path.startsWith("/") || /[?#\s]/.test(path))
    throw Error("Informe um caminho WebSocket válido (por exemplo /mqtt).");
  const keepalive = Number(c.keepalive);
  if (!Number.isInteger(keepalive) || keepalive < 5 || keepalive > 600)
    throw Error("Keep Alive deve estar entre 5 e 600 segundos.");
  return `${c.protocol}://${host}:${port}${path}`;
}
export function uniqueId() {
  return globalThis.crypto?.randomUUID?.() || Date.now().toString(36)+"-"+Math.random().toString(36).slice(2);
}
export function clientId(prefix) {
  return (String(prefix || "ifpa-dashboard").replace(/[^a-zA-Z0-9_-]/g,"-").slice(0,30) || "ifpa-dashboard") + "-" + uniqueId().slice(0,12);
}
export function makeCommand(command, session, uptime, id = uniqueId()) {
  if (!COMMANDS.includes(command) || !session || !Number.isInteger(uptime) || uptime < 0) throw Error("Comando ou sessão inválida.");
  return {command, request_id:id, session, issued_uptime_s:uptime};
}
export function matchResult(pending, event, retained) {
  if (!pending || pending.status !== "waiting" || retained ||
      event.command !== pending.command || event.requestId !== pending.id || event.session !== pending.session) return null;
  if (event.name === "command_accepted") return "ack";
  if (event.name === "command_rejected") return "rejected";
  return null;
}
