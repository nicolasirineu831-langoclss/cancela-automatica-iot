import { TOPICS, SUBSCRIPTIONS, defaultState } from "./config.js";

const $ = id => document.getElementById(id);
const state = defaultState();
const events = [], messages = [];
let client = null, toastTimer = null;
const titles = {dashboard:"Dashboard geral",controle:"Controle manual",monitoramento:"Monitoramento",automacao:"Automação",mqtt:"Conexão MQTT",historico:"Histórico de eventos",config:"Configurações",sobre:"Sobre o projeto"};

function toast(message){const el=$("toast");if(!el)return;el.textContent=message;el.classList.add("show");clearTimeout(toastTimer);toastTimer=setTimeout(()=>el.classList.remove("show"),3200)}
function stamp(){return new Date().toLocaleString("pt-BR")}
function time(){return new Date().toLocaleTimeString("pt-BR")}
function esc(v){return String(v??"").replace(/[&<>"']/g,c=>({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;"}[c]))}
function addEvent(name,device,description,kind="info"){events.unshift({when:stamp(),name,device,description,kind});if(events.length>150)events.pop();renderEvents()}
function renderEvents(){
  const rows=events.slice(0,50);
  if($("recentEvents"))$("recentEvents").innerHTML=rows.length?rows.slice(0,5).map(e=>`<div class="event-row"><b>${esc(e.name)}</b><span>${esc(e.when)}</span></div>`).join(""):'<p class="empty">Nenhum evento recebido nesta sessão.</p>';
  if($("historyRows"))$("historyRows").innerHTML=rows.length?rows.map(e=>`<tr><td>${esc(e.when)}</td><td><span class="event-kind ${esc(e.kind)}">${esc(e.name)}</span></td><td>${esc(e.device)}</td><td>${esc(e.description)}</td></tr>`).join(""):'<tr><td colspan="4" class="empty">Nenhum evento registrado.</td></tr>';
}
function boolValue(v){if(typeof v==="boolean")return v;const s=String(v).toLowerCase();return ["1","true","on","ligado","ativo","detected","motion","yes"].includes(s)}
function parsePayload(payload){try{return JSON.parse(payload)}catch{return payload}}
function gateLabel(value){const s=String(value??"").toLowerCase();if(s.includes("open")||s.includes("abert"))return s.includes("ing")||s.includes("opening")?"Abrindo":"Aberta";if(s.includes("clos")||s.includes("fech"))return s.includes("ing")||s.includes("closing")?"Fechando":"Fechada";if(s.includes("mov"))return "Em movimento";if(s.includes("stop")||s.includes("parad"))return "Parada";if(s.includes("error")||s.includes("erro"))return "Em falha";return "Indisponível"}
function setDot(id,kind){const el=$(id);if(!el)return;el.className="status-dot "+kind}
function renderSafety(){
  const safe=state.safety;let label="Desconhecida",detail=safe.detail||"Proteção física não confirmada",kind="unknown";
  if(safe.state==="obstacle"){label="Obstáculo detectado";detail="Fechamento bloqueado pelo estado reportado";kind="danger"}
  else if(safe.state==="free"&&safe.sensorInstalled&&safe.closePermitted){label="Área livre";detail="Proteção instalada e permissão reportada pelo controlador";kind="good"}
  else if(safe.state==="fault"){label="Falha no sensor";detail=safe.detail||"Falha informada pelo dispositivo";kind="danger"}
  else if(safe.state==="blocked"){label="Fechamento bloqueado";detail=safe.detail||"Controlador não autorizou o fechamento";kind="warn"}
  $("safetyState").textContent=label;$("safetyDetail").textContent=detail;$("safetyChipText").textContent=label;
  if($("monitorSafety"))$("monitorSafety").textContent=label;
  if($("monitorSafetyDetail"))$("monitorSafetyDetail").textContent=detail;
  if($("mqttSafetyStatus"))$("mqttSafetyStatus").textContent=label;
  setDot("safetyChipDot",kind);if($("monitorSafetyDot"))$("monitorSafetyDot").className="led "+(kind==="good"?"green on":kind==="danger"?"red on":"");
  const alert=$("safetyAlert");if(alert){alert.className="notice "+(kind==="good"?"safe":kind==="danger"?"danger":"warning");alert.textContent=kind==="good"?"Proteção reportada como instalada e área livre. A permissão física continua sob responsabilidade do controlador.":`FECHAMENTO BLOQUEADO: ${label.toUpperCase()}. ${detail}.`}
  document.querySelectorAll('[data-command="CLOSE"]').forEach(b=>{b.disabled=!(safe.state==="free"&&safe.sensorInstalled&&safe.closePermitted);b.title=b.disabled?"Fechamento indisponível: não há confirmação válida de proteção física.":"Enviar comando de fechamento"});
}
function render(){
  $("gateState").textContent=state.gate;$("controlGateState").textContent=state.gate;$("gateCaption").textContent=state.gate;
  const arm=$("gateArm");arm.classList.remove("open","opening","closing");if(state.gate==="Aberta")arm.classList.add("open");if(state.gate==="Abrindo")arm.classList.add("opening");if(state.gate==="Fechando")arm.classList.add("closing");
  $("motionState").textContent=state.motion;$("monitorMotion").textContent=state.motion;
  $("motionTime").textContent=state.lastMotion?`Última detecção: ${state.lastMotion}`:"Aguardando leitura";$("monitorMotionTime").textContent=state.lastMotion||"—";
  $("greenState").textContent=state.green===null?"Desconhecido":state.green?"Ligado":"Desligado";$("redState").textContent=state.red===null?"Desconhecido":state.red?"Ligado":"Desligado";
  if($("monitorGreen"))$("monitorGreen").textContent=$("greenState").textContent;if($("monitorRed"))$("monitorRed").textContent=$("redState").textContent;
  ["greenLamp","greenLamp2"].forEach(id=>$(id)?.classList.toggle("on",state.green===true));["redLamp","redLamp2"].forEach(id=>$(id)?.classList.toggle("on",state.red===true));
  $("espState").textContent=state.esp===null?"Desconhecido":state.esp?"Conectado":"Desconectado";$("lastSeen").textContent=state.lastSeen?`Última mensagem: ${state.lastSeen}`:"Sem comunicação confirmada";$("controlUpdated").textContent=state.lastSeen||"—";
  $("espChipText").textContent=state.esp===null?"Desconhecido":state.esp?"Conectado":"Desconectado";setDot("espChipDot",state.esp===true?"good":state.esp===false?"danger":"unknown");
  $("gateChipText").textContent=state.gate;setDot("gateChipDot",state.gate==="Aberta"?"good":state.gate==="Fechada"?"danger":state.gate.includes("mov")||state.gate.includes("Abr")?"warn":"unknown");
  $("deviceCount").textContent=state.esp===true?"1":"0";renderSafety();
}
function recordMessage(direction,topic,payload){const row={when:time(),direction,topic,payload};messages.unshift(row);if(messages.length>100)messages.pop();$("messageCount").textContent=`${messages.length} mensagens`;
  if($("messageRows"))$("messageRows").innerHTML=messages.slice(0,25).map(m=>`<tr><td>${esc(m.when)}</td><td>${esc(m.topic)}</td><td><code>${esc(m.payload)}</code></td></tr>`).join("");
  if($("mqttRows"))$("mqttRows").innerHTML=messages.slice(0,50).map(m=>`<tr><td>${esc(m.when)}</td><td>${esc(m.direction)}</td><td>${esc(m.topic)}</td><td><code>${esc(m.payload)}</code></td></tr>`).join("");$("mqttLastMessage").textContent=row.when;
}
function handleMessage(topic,raw){
  const data=parsePayload(raw);state.lastSeen=time();
  if(topic===TOPICS.gate){const v=typeof data==="object"&&data!==null?(data.state??data.status):data;state.gate=gateLabel(v);addEvent("Estado da cancela","Cancela",`Estado reportado: ${state.gate}`,state.gate==="Em falha"?"danger":"info")}
  if(topic===TOPICS.motion){const v=typeof data==="object"&&data!==null?(data.motion??data.detected??data.state):data;const active=boolValue(v);state.motion=active?"Movimento detectado":"Sem movimento";if(active)state.lastMotion=time();addEvent("Leitura do sensor","Sensor",state.motion,active?"warn":"info")}
  if(topic===TOPICS.green){const v=typeof data==="object"&&data!==null?(data.state??data.on):data;state.green=boolValue(v);addEvent("Estado do LED verde","LED verde",state.green?"Ligado":"Desligado")}
  if(topic===TOPICS.red){const v=typeof data==="object"&&data!==null?(data.state??data.on):data;state.red=boolValue(v);addEvent("Estado do LED vermelho","LED vermelho",state.red?"Ligado":"Desligado")}
  if(topic===TOPICS.esp){const v=typeof data==="object"&&data!==null?(data.online??data.status):data;state.esp=boolValue(v);addEvent("Status do ESP32","ESP32",state.esp?"Online":"Offline",state.esp?"good":"danger")}
  if(topic===TOPICS.safety){
    const d=typeof data==="object"&&data!==null?data:{state:data};const rawState=String(d.state??d.status??"unknown").toLowerCase();
    const obstacle=d.obstacle===undefined?null:boolValue(d.obstacle);const installed=boolValue(d.sensor_installed??d.sensorInstalled??false);const permitted=boolValue(d.close_permitted??d.closePermitted??false);
    let normalized="unknown";if(obstacle===true||rawState.includes("obstacle")||rawState.includes("ocup"))normalized="obstacle";else if(rawState.includes("fault")||rawState.includes("falha"))normalized="fault";else if(rawState.includes("blocked")||rawState.includes("bloque"))normalized="blocked";else if((rawState.includes("free")||rawState.includes("livre"))&&installed&&permitted&&obstacle===false)normalized="free";
    state.safety={state:normalized,obstacle,sensorInstalled:installed,closePermitted:permitted,detail:String(d.detail??d.reason??(installed?"Aguardando confirmação segura":"Sensor de proteção não instalado ou não informado"))};
    addEvent("Estado de segurança","Proteção",normalized==="free"?"Área livre confirmada":normalized==="obstacle"?"Obstáculo detectado":"Proteção não confirmada",normalized==="free"?"good":"danger");
  }
  if(topic===TOPICS.events){const ev=typeof data==="object"&&data!==null?(data.event??JSON.stringify(data)):data;addEvent("Evento do dispositivo","ESP32",String(ev),String(ev).includes("fault")?"danger":"info")}
  render();recordMessage("RECEBIDO",topic,raw);
}
function setConnection(connected,label){
  $("topConnection").textContent=label;$("sideConnection").textContent=label;$("mqttStatus").textContent=label;$("mqttChipText").textContent=label;
  const kind=connected?"good":label.toLowerCase().includes("conectando")||label.toLowerCase().includes("reconectando")?"warn":"danger";setDot("mqttChipDot",kind);
  $("topDot").style.background=connected?"var(--green)":kind==="warn"?"var(--amber)":"#e5231b";$("sideDot").style.background=$("topDot").style.background;
  $("sideDot").parentElement.classList.toggle("connected",connected);$("topDot").parentElement.classList.toggle("connected",connected);
  $("modeTag").textContent=connected?"MQTT CONECTADO":"AGUARDANDO MQTT";$("mqttConnectedAt").textContent=connected?stamp():"—";
}
function connectMQTT(config){
  if(!window.mqtt){toast("Biblioteca MQTT.js não carregou. Verifique a internet.");return}
  if(client){client.end(true);client=null}
  const url=`${config.protocol}://${config.host}:${config.port}${config.path.startsWith("/")?config.path:"/"+config.path}`;setConnection(false,"Conectando...");
  try{client=window.mqtt.connect(url,{clientId:config.clientId||`ifpa-web-${Math.random().toString(16).slice(2,8)}`,username:config.username||undefined,password:config.password||undefined,keepalive:Number(config.keepalive)||30,clean:true,reconnectPeriod:3000,connectTimeout:10000});
    client.on("connect",()=>{setConnection(true,"Conectado");toast("Conexão MQTT estabelecida.");SUBSCRIPTIONS.forEach(t=>client.subscribe(t,{qos:Number(config.qos)||0},err=>{if(err)recordMessage("ERRO",t,err.message)}));addEvent("Broker conectado","MQTT",url,"good")});
    client.on("reconnect",()=>setConnection(false,"Reconectando..."));client.on("close",()=>setConnection(false,"Desconectado"));client.on("offline",()=>setConnection(false,"Offline"));
    client.on("error",err=>{setConnection(false,"Erro de conexão");recordMessage("ERRO","broker",err.message);toast("Falha MQTT: "+err.message)});client.on("message",(topic,payload)=>handleMessage(topic,payload.toString()));
  }catch(e){setConnection(false,"Erro de configuração");toast(e.message)}
}
function publishCommand(command){
  if(!client||!client.connected){toast("Conecte ao broker MQTT antes de enviar comandos.");return}
  if(command==="CLOSE"&&!(state.safety.state==="free"&&state.safety.sensorInstalled&&state.safety.closePermitted)){toast("Fechamento bloqueado: não há confirmação de proteção física e área livre.");addEvent("Fechamento bloqueado","Dashboard","Estado de segurança não confirmado","danger");return}
  const payload=JSON.stringify({command,source:"dashboard-ifpa",timestamp:new Date().toISOString()});
  client.publish(TOPICS.command,payload,{qos:1},err=>{const message=err?`Falha ao publicar: ${err.message}`:`Comando ${command==="OPEN"?"ABRIR":"FECHAR"} publicado. Aguardando confirmação do ESP32.`;$("commandFeedback").textContent=message;recordMessage(err?"ERRO":"ENVIADO",TOPICS.command,payload);addEvent(err?"Falha no comando":"Comando enviado","Dashboard",message,err?"danger":"info");toast(message)});
}
function readConfig(){return {host:$("host").value.trim(),port:$("port").value.trim(),protocol:$("protocol").value,path:$("path").value.trim()||"/mqtt",clientId:$("clientId").value.trim(),username:$("username").value,password:$("password").value,keepalive:$("keepalive").value,qos:$("qos").value}}
function validConfig(c){if(!c.host||!c.port){toast("Informe o host e a porta WebSocket do broker.");return false}if(location.protocol==="https:"&&c.protocol==="ws"){toast("Esta página usa HTTPS. Selecione WSS para evitar conteúdo misto.");return false}return true}
function closeSidebar(){
  $("sidebar").classList.remove("open");
  $("sidebarBackdrop").classList.remove("visible");
  $("menuBtn").setAttribute("aria-expanded","false");
  $("menuBtn").setAttribute("aria-label","Abrir menu de navegação");
}
function toggleSidebar(){
  const open=$("sidebar").classList.toggle("open");
  $("sidebarBackdrop").classList.toggle("visible",open);
  $("menuBtn").setAttribute("aria-expanded",String(open));
  $("menuBtn").setAttribute("aria-label",open?"Fechar menu de navegação":"Abrir menu de navegação");
}
function navigate(page){
  const target=$("page-"+page);
  if(!target)return;
  document.querySelectorAll(".page").forEach(p=>p.classList.toggle("active",p===target));
  document.querySelectorAll(".nav-link").forEach(b=>b.classList.toggle("active",b.dataset.page===page));
  $("pageTitle").textContent=titles[page]||"Projeto IoT";
  closeSidebar();
  window.scrollTo({top:0,behavior:"smooth"});
}
document.querySelectorAll(".nav-link").forEach(btn=>btn.addEventListener("click",()=>navigate(btn.dataset.page)));
document.querySelectorAll("[data-goto]").forEach(btn=>btn.addEventListener("click",()=>navigate(btn.dataset.goto)));
$("menuBtn").addEventListener("click",toggleSidebar);
$("sidebarBackdrop").addEventListener("click",closeSidebar);
document.addEventListener("keydown",e=>{if(e.key==="Escape")closeSidebar()});
document.querySelectorAll("[data-command]").forEach(b=>b.addEventListener("click",()=>publishCommand(b.dataset.command)));
$("mqttForm").addEventListener("submit",e=>{e.preventDefault();const c=readConfig();if(validConfig(c))connectMQTT(c)});
$("testConnection").addEventListener("click",()=>{const c=readConfig();if(validConfig(c)){connectMQTT(c);toast("Teste iniciado. Confira o estado e o monitor de mensagens.")}});
$("disconnectBtn").addEventListener("click",()=>{if(client){client.end(true);client=null}setConnection(false,"Desconectado");addEvent("Broker desconectado","MQTT","Desconexão solicitada","warn")});
$("saveConfig").addEventListener("click",()=>{const c=readConfig();delete c.password;localStorage.setItem("ifpa-mqtt-config",JSON.stringify(c));toast("Parâmetros sem senha salvos neste navegador.")});
$("clearMessages").addEventListener("click",()=>{messages.length=0;recordMessage("SISTEMA","visualização","Lista limpa")});
$("clearHistory").addEventListener("click",()=>{if(confirm("Limpar o histórico desta sessão?")){events.length=0;renderEvents()}});
$("historySearch").addEventListener("input",e=>{const q=e.target.value.toLowerCase();const filtered=events.filter(x=>JSON.stringify(x).toLowerCase().includes(q));$("historyRows").innerHTML=filtered.length?filtered.map(x=>`<tr><td>${esc(x.when)}</td><td>${esc(x.name)}</td><td>${esc(x.device)}</td><td>${esc(x.description)}</td></tr>`).join(""):'<tr><td colspan="4" class="empty">Nenhum resultado.</td></tr>'});
$("automationToggle").addEventListener("change",e=>{if(e.target.checked){e.target.checked=false;toast("Automação não habilitada: a proteção física ainda não foi validada.")}$("automationStatus").textContent="Automação permanece desabilitada por segurança."});
$("resetUi").addEventListener("click",()=>{if(confirm("Restaurar os parâmetros visuais?")){localStorage.removeItem("ifpa-mqtt-config");location.reload()}});
$("topicList").innerHTML=SUBSCRIPTIONS.map(t=>`<div class="topic">${esc(t)}</div>`).join("");
try{const saved=JSON.parse(localStorage.getItem("ifpa-mqtt-config")||"{}");["host","port","protocol","path","clientId","username","keepalive","qos"].forEach(k=>{if(saved[k]!==undefined)$(k).value=saved[k]})}catch{}
setInterval(()=>$("clock").textContent=stamp(),1000);$("clock").textContent=stamp();render();renderEvents();
