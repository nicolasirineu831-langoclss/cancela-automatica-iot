import {TOPICS,SUBSCRIPTIONS,defaultState} from "./config.js";
import {MqttController} from "./mqtt.js";

const $ = id => document.getElementById(id);
const state = defaultState();
const events = [], messages = [], commands = [];
let client = null, mqttController = null, toastTimer;
const titles = {dashboard:"Dashboard geral",controle:"Controle manual",monitoramento:"Monitoramento",automacao:"Automação",mqtt:"Conexão MQTT",historico:"Histórico de eventos",config:"Configurações",sobre:"Sobre o projeto"};

function toast(message){const el=$("toast");el.textContent=message;el.classList.add("show");clearTimeout(toastTimer);toastTimer=setTimeout(()=>el.classList.remove("show"),3000)}
function time(){return new Date().toLocaleTimeString("pt-BR")}
function stamp(){return new Date().toLocaleString("pt-BR")}
function addEvent(name,device,description){events.unshift({when:stamp(),name,device,description});renderEvents()}
function renderEvents(){const rows=events.slice(0,30);$("recentEvents").innerHTML=rows.length?rows.slice(0,5).map(e=>`<div class="event-row"><b>${esc(e.name)}</b><span>${esc(e.when)}</span></div>`).join(""):'<p class="empty">Nenhum evento recebido nesta sessão.</p>';$("historyRows").innerHTML=rows.length?rows.map(e=>`<tr><td>${esc(e.when)}</td><td>${esc(e.name)}</td><td>${esc(e.device)}</td><td>${esc(e.description)}</td></tr>`).join(""):'<tr><td colspan="4" class="empty">Nenhum evento registrado.</td></tr>'}
function esc(v){return String(v??"").replace(/[&<>"']/g,c=>({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;"}[c]))}
function boolValue(v){if(typeof v==="boolean")return v;const s=String(v).toLowerCase();return ["1","true","on","ligado","ativo","detected","motion"].includes(s)}
function render(){
  $("gateState").textContent=state.gate;$("controlGateState").textContent=state.gate;$("gateCaption").textContent=state.gate;
  $("gateArm").classList.toggle("open",state.gate.toLowerCase().includes("aberta"));
  const motion=state.motion;$("motionState").textContent=motion;$("monitorMotion").textContent=motion;
  $("motionTime").textContent=state.lastMotion?`Última detecção: ${state.lastMotion}`:"Aguardando leitura";
  $("monitorMotionTime").textContent=state.lastMotion||"—";
  $("greenState").textContent=state.green===null?"Desconhecido":state.green?"Ligado":"Desligado";
  $("redState").textContent=state.red===null?"Desconhecido":state.red?"Ligado":"Desligado";
  $("monitorGreen").textContent=$("greenState").textContent;$("monitorRed").textContent=$("redState").textContent;
  ["greenLamp","greenLamp2"].forEach(id=>$(id).classList.toggle("on",state.green===true));
  ["redLamp","redLamp2"].forEach(id=>$(id).classList.toggle("on",state.red===true));
  $("espState").textContent=state.esp?"Conectado":"Desconectado";$("lastSeen").textContent=state.lastSeen?`Última mensagem: ${state.lastSeen}`:"Sem comunicação confirmada";
  $("controlUpdated").textContent=state.lastSeen||"—";
}
function recordMessage(direction,topic,payload){const row={when:time(),direction,topic,payload};messages.unshift(row);if(messages.length>100)messages.pop();$("messageCount").textContent=`${messages.length} mensagens`;$("messageRows").innerHTML=messages.slice(0,25).map(m=>`<tr><td>${esc(m.when)}</td><td>${esc(m.topic)}</td><td><code>${esc(m.payload)}</code></td></tr>`).join("");$("mqttRows").innerHTML=messages.slice(0,50).map(m=>`<tr><td>${esc(m.when)}</td><td>${esc(m.direction)}</td><td>${esc(m.topic)}</td><td><code>${esc(m.payload)}</code></td></tr>`).join("");$("mqttLastMessage").textContent=row.when}
function parsePayload(payload){try{return JSON.parse(payload)}catch{return payload}}
function handleMessage(topic,raw){
  const data=parsePayload(raw);state.lastSeen=time();
  if(topic===TOPICS.gate){const v=typeof data==="object"?(data.state??data.status):data;const s=String(v).toLowerCase();state.gate=s.includes("open")||s.includes("abert")?"Aberta":s.includes("clos")||s.includes("fech")?"Fechada":s.includes("mov")?"Em movimento":"Indisponível";addEvent("Estado da cancela", "Cancela", `Estado reportado: ${state.gate}`)}
  if(topic===TOPICS.motion){const v=typeof data==="object"?(data.motion??data.detected??data.state):data;const active=boolValue(v);state.motion=active?"Movimento detectado":"Sem movimento";if(active)state.lastMotion=time();addEvent("Leitura do sensor","Sensor",state.motion)}
  if(topic===TOPICS.green){const v=typeof data==="object"?(data.state??data.on):data;state.green=boolValue(v);addEvent("Estado do LED verde","LED verde",state.green?"Ligado":"Desligado")}
  if(topic===TOPICS.red){const v=typeof data==="object"?(data.state??data.on):data;state.red=boolValue(v);addEvent("Estado do LED vermelho","LED vermelho",state.red?"Ligado":"Desligado")}
  if(topic===TOPICS.esp){const v=typeof data==="object"?(data.online??data.status):data;state.esp=boolValue(v);addEvent("Status do ESP32","ESP32",state.esp?"Online":"Offline")}
  if(topic===TOPICS.events)addEvent("Evento do dispositivo","ESP32",typeof data==="string"?data:JSON.stringify(data));
  render();recordMessage("RECEBIDO",topic,raw);
}
function setConnection(connected,label){$("topConnection").textContent=label;$("sideConnection").textContent=label;$("mqttStatus").textContent=label;$("topDot").style.background=connected?"var(--green)":"#69747c";$("sideDot").style.background=connected?"var(--green)":"#69747c";$("sideDot").parentElement.classList.toggle("connected",connected);$("topDot").parentElement.classList.toggle("connected",connected);$("modeTag").textContent=connected?"MODO REAL · MQTT CONECTADO":"MODO REAL · AGUARDANDO MQTT";$("mqttConnectedAt").textContent=connected?stamp():"—"}
function connectMQTT(config){
  if(!window.mqtt){toast("Biblioteca MQTT.js não carregou. Verifique sua conexão.");return}
  if(client){client.end(true);client=null}
  const url=`${config.protocol}://${config.host}:${config.port}${config.path.startsWith("/")?config.path:"/"+config.path}`;
  setConnection(false,"Conectando...");
  try{
    client=mqtt.connect(url,{clientId:config.clientId||`ifpa-web-${Math.random().toString(16).slice(2,8)}`,username:config.username||undefined,password:config.password||undefined,keepalive:Number(config.keepalive)||30,clean:true,reconnectPeriod:3000,connectTimeout:10000});
    client.on("connect",()=>{setConnection(true,"Conectado");toast("Conexão MQTT estabelecida.");SUBSCRIPTIONS.forEach(t=>client.subscribe(t,{qos:Number(config.qos)||0},err=>{if(err)recordMessage("ERRO",t,err.message)}));addEvent("Broker conectado","MQTT",url)});
    client.on("reconnect",()=>setConnection(false,"Reconectando..."));
    client.on("close",()=>setConnection(false,"Desconectado"));
    client.on("offline",()=>setConnection(false,"Offline"));
    client.on("error",err=>{setConnection(false,"Erro de conexão");recordMessage("ERRO","broker",err.message);toast("Falha MQTT: "+err.message)});
    client.on("message",(topic,payload)=>handleMessage(topic,payload.toString()));
  }catch(e){setConnection(false,"Erro de configuração");toast(e.message)}
}
function publishCommand(command){
  if(!client||!client.connected){toast("Conecte ao broker MQTT antes de enviar comandos.");return}
  const payload=JSON.stringify({command,source:"dashboard-ifpa",timestamp:new Date().toISOString()});
  client.publish(TOPICS.command,payload,{qos:1},err=>{
    const message=err?`Falha ao publicar: ${err.message}`:`Comando ${command==="OPEN"?"ABRIR":"FECHAR"} publicado. Aguardando confirmação do ESP32.`;
    $("commandFeedback").textContent=message;recordMessage(err?"ERRO":"ENVIADO",TOPICS.command,payload);addEvent("Comando enviado","Dashboard",message);toast(message);
  });
}
function readConfig(){return {host:$("host").value.trim(),port:$("port").value.trim(),protocol:$("protocol").value,path:$("path").value.trim()||"/mqtt",clientId:$("clientId").value.trim(),username:$("username").value,password:$("password").value,keepalive:$("keepalive").value,qos:$("qos").value}}
function validConfig(c){if(!c.host||!c.port){toast("Informe o host e a porta WebSocket do broker.");return false}if(c.protocol==="wss"&&location.protocol==="https:"&& !c.host){return false}return true}

document.querySelectorAll(".nav-link").forEach(btn=>btn.addEventListener("click",()=>navigate(btn.dataset.page)));
document.querySelectorAll("[data-goto]").forEach(btn=>btn.addEventListener("click",()=>navigate(btn.dataset.goto)));
function navigate(page){document.querySelectorAll(".page").forEach(p=>p.classList.toggle("active",p.id===`page-${page}`));document.querySelectorAll(".nav-link").forEach(b=>b.classList.toggle("active",b.dataset.page===page));$("pageTitle").textContent=titles[page]||"Projeto IoT";$("sidebar").classList.remove("open")}
$("menuBtn").addEventListener("click",()=>$("sidebar").classList.toggle("open"));
document.querySelectorAll("[data-command]").forEach(b=>b.addEventListener("click",()=>publishCommand(b.dataset.command)));
$("mqttForm").addEventListener("submit",e=>{e.preventDefault();const c=readConfig();if(validConfig(c))connectMQTT(c)});
$("disconnectBtn").addEventListener("click",()=>{if(client){client.end(true);client=null}setConnection(false,"Desconectado");addEvent("Broker desconectado","MQTT","Desconexão solicitada")});
$("saveConfig").addEventListener("click",()=>{const c=readConfig();delete c.password;localStorage.setItem("ifpa-mqtt-config",JSON.stringify(c));toast("Parâmetros sem senha salvos neste navegador.")});
$("clearMessages").addEventListener("click",()=>{messages.length=0;recordMessage("SISTEMA","visualização","Lista limpa")});
$("clearHistory").addEventListener("click",()=>{if(confirm("Limpar o histórico desta sessão?")){events.length=0;renderEvents()}});
$("historySearch").addEventListener("input",e=>{const q=e.target.value.toLowerCase();const filtered=events.filter(x=>JSON.stringify(x).toLowerCase().includes(q));$("historyRows").innerHTML=filtered.length?filtered.map(x=>`<tr><td>${esc(x.when)}</td><td>${esc(x.name)}</td><td>${esc(x.device)}</td><td>${esc(x.description)}</td></tr>`).join(""):'<tr><td colspan="4" class="empty">Nenhum resultado.</td></tr>'});
$("automationToggle").addEventListener("change",e=>{if(e.target.checked){e.target.checked=false;toast("Automação não habilitada: valide os dispositivos de segurança e a lógica no controlador primeiro.")}$("automationStatus").textContent="Automação permanece desabilitada por segurança."});
$("resetUi").addEventListener("click",()=>{if(confirm("Restaurar os parâmetros visuais?")){localStorage.removeItem("ifpa-mqtt-config");location.reload()}});
$("topicList").innerHTML=SUBSCRIPTIONS.map(t=>`<div class="topic">${t}</div>`).join("");
try{const saved=JSON.parse(localStorage.getItem("ifpa-mqtt-config")||"{}");["host","port","protocol","path","clientId","username","keepalive","qos"].forEach(k=>{if(saved[k]!==undefined)$(k).value=saved[k]})}catch{}
setInterval(()=>$("clock").textContent=stamp(),1000);$("clock").textContent=stamp();render();renderEvents();
