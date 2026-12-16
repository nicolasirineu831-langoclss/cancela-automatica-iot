import { TOPICS, SUBSCRIPTIONS, BROKER_DEFAULTS, TIMING, defaultState } from "./config.js";
import { parsePayload, parseDistance, parseGate, parseLed, parseEspStatus, parseSafety, parseEvent, parseMode, fmtAge } from "./parsers.js";

import { brokerURL, clientId, makeCommand, matchResult } from "./protocol.js";

const $ = id => document.getElementById(id);
const setText = (id, v) => { const el = $(id); if (el) el.textContent = v; };
const state = defaultState();
const events = [], messages = [];
const topicStats = {};            // último recebimento por tópico (diagnóstico)
let client = null, toastTimer = null, brokerUp = false, pending = null;
const titles = {dashboard:"Dashboard geral",controle:"Controle manual",monitoramento:"Monitoramento",automacao:"Automação",mqtt:"Conexão MQTT",historico:"Histórico de eventos",config:"Configurações",sobre:"Sobre o projeto"};
let connectionAttempt = 0;

function toast(message){const el=$("toast");if(!el)return;el.textContent=message;el.classList.add("show");clearTimeout(toastTimer);toastTimer=setTimeout(()=>el.classList.remove("show"),3600)}
function stamp(){return new Date().toLocaleString("pt-BR")}
function time(){return new Date().toLocaleTimeString("pt-BR")}
function esc(v){return String(v??"").replace(/[&<>"']/g,c=>({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;"}[c]))}
function setDot(id,kind){const el=$(id);if(!el)return;el.className="status-dot "+kind}

/* ---------- Histórico de eventos ---------- */
function addEvent(name,device,description,kind="info"){events.unshift({when:stamp(),name,device,description,kind});if(events.length>150)events.pop();renderEvents()}
function eventRow(e){return `<tr><td>${esc(e.when)}</td><td><span class="event-kind ${esc(e.kind)}">${esc(e.name)}</span></td><td>${esc(e.device)}</td><td>${esc(e.description)}</td></tr>`}
function renderEvents(){
  const rows=events.slice(0,50);
  if($("recentEvents"))$("recentEvents").innerHTML=rows.length?rows.slice(0,5).map(e=>`<div class="event-row"><b>${esc(e.name)}</b><span>${esc(e.when)}</span></div>`).join(""):'<p class="empty">Nenhum evento recebido nesta sessão.</p>';
  if($("historyRows"))$("historyRows").innerHTML=rows.length?rows.map(eventRow).join(""):'<tr><td colspan="4" class="empty">Nenhum evento registrado.</td></tr>';
}

/* ---------- Validade dos dados: "ao vivo" x desatualizado ---------- */
// O ESP32 só é considerado online se o broker estiver conectado, o último status for online=true
// E tiver chegado mensagem NÃO retida do ESP32 recentemente. Valor retido sozinho não prova nada.
function isLive(){return brokerUp&&state.esp===true&&state.lastLive!==null&&(Date.now()-state.lastLive)<=TIMING.espLiveMs}
function commandReady(){return isLive()&&!!state.espSession&&Number.isInteger(state.espInfo?.uptime_s)&&(!pending||pending.status!=="waiting")}
function topicLive(topic){return isLive()&&topicStats[topic]?.liveAt!=null&&Date.now()-topicStats[topic].liveAt<=TIMING.espLiveMs}
function sensorFresh(){return isLive()&&state.sensorLiveAt!==null&&(Date.now()-state.sensorLiveAt)<=TIMING.sensorFreshMs}
function effectiveSafety(){
  if(topicLive(TOPICS.safety))return state.safety;
  return {state:"unknown",obstacle:null,sensorInstalled:false,closePermitted:false,detail:"ESP32 sem comunicação ao vivo: proteção não confirmada"};
}
function closeAllowed(){
  const safe=effectiveSafety();
  return commandReady() && topicLive(TOPICS.gate) && state.gateRaw==="OPEN" &&
    safe.demoMode===true && safe.state==="demo_ready" && safe.closePermitted===true && safe.obstacle===false;
}
function espView(){
  if(!brokerUp)return{text:"Desconhecido",kind:"unknown",detail:"Sem conexão com o broker"};
  if(state.esp===false)return{text:"Desconectado",kind:"danger",detail:"O broker informou que o ESP32 está offline"};
  if(state.esp===true){
    if(isLive()){const i=state.espInfo||{};const bits=[i.ip&&`IP ${i.ip}`,i.rssi!=null&&`Wi-Fi ${i.rssi} dBm`,i.fw&&`fw ${i.fw}`].filter(Boolean).join(" · ");return{text:"Conectado",kind:"good",detail:`Última mensagem ao vivo: ${new Date(state.lastLive).toLocaleTimeString("pt-BR")}${bits?" · "+bits:""}`}}
    return{text:"Sem resposta",kind:"warn",detail:state.lastLive?`Sem mensagens ao vivo ${fmtAge(Date.now()-state.lastLive)}`:"Status online está retido no broker, mas nenhuma mensagem ao vivo chegou"};
  }
  return{text:"Desconhecido",kind:"unknown",detail:"Nenhum heartbeat do ESP32 recebido"};
}

/* ---------- Renderização ---------- */
function renderSafety(){
  const safe=effectiveSafety();let label="Desconhecida",detail=safe.detail||"Proteção física não confirmada",kind="unknown";
  if(safe.state==="obstacle"){label="Obstáculo detectado";detail=safe.detail||"Fechamento bloqueado pelo estado reportado";kind="danger"}
  else if(safe.state==="free"&&safe.sensorInstalled&&safe.closePermitted){label="Área livre";detail=safe.detail||"Proteção instalada e permissão reportada pelo controlador";kind="good"}
  else if(safe.state==="demo_ready"){label="Maquete: fechamento liberado";kind="warn"}
  else if(safe.state==="demo_wait"){label="Maquete: aguardando";kind="warn"}
  else if(safe.state==="fault"){label="Falha no sensor";detail=safe.detail||"Falha informada pelo dispositivo";kind="danger"}
  else if(safe.state==="blocked"){label="Fechamento bloqueado";detail=safe.detail||"Controlador não autorizou o fechamento";kind="warn"}
  setText("safetyState",label);setText("safetyDetail",detail);setText("safetyChipText",label);
  setText("monitorSafety",label);setText("monitorSafetyDetail",detail);setText("mqttSafetyStatus",label);
  setDot("safetyChipDot",kind);if($("monitorSafetyDot"))$("monitorSafetyDot").className="led "+(kind==="good"?"green on":kind==="danger"?"red on":"");
  const alert=$("safetyAlert");if(alert){alert.className="notice "+(kind==="good"?"safe":kind==="danger"?"danger":"warning");alert.textContent=safe.demoMode===true?`${label}. ${detail}. Somente maquete didática.`:kind==="good"?"Proteção reportada como instalada e área livre. O controlador (ESP32) ainda confere o obstáculo antes de fechar.":`FECHAMENTO BLOQUEADO: ${label.toUpperCase()}. ${detail}.`}
  const ok=closeAllowed();
  document.querySelectorAll('[data-command="CLOSE"]').forEach(b=>{b.disabled=!ok;b.title=ok?"Enviar comando de fechamento da maquete":"Aguarde a cancela aberta e 5 segundos sem aproximação."});
}
function render(){
  const live=isLive(),now=Date.now(),gateLive=topicLive(TOPICS.gate),modeLive=topicLive(TOPICS.mode);
  // Cancela
  let gateText=state.gate,gateCaption=state.gate;
  if(state.gateAt===null){gateText="Indisponível";gateCaption="Estado não confirmado"}
  else if(!gateLive){gateText="Sem confirmação";gateCaption=`Último estado: ${state.gate} (${fmtAge(now-state.gateAt)}) — ESP32 sem comunicação`}
  setText("gateState",gateText);setText("controlGateState",gateText);setText("gateCaption",gateCaption);
  const arm=$("gateArm");if(arm){arm.classList.remove("open","opening","closing");if(gateLive){if(state.gateRaw==="OPEN")arm.classList.add("open");if(state.gateRaw==="OPENING")arm.classList.add("opening");if(state.gateRaw==="CLOSING")arm.classList.add("closing")}}
  setText("gateChipText",gateLive?state.gate:(state.gateAt===null?"Indisponível":"Sem confirmação"));
  setDot("gateChipDot",!gateLive?"unknown":state.gateRaw==="OPEN"?"good":state.gateRaw==="CLOSED"?"danger":(state.gateRaw==="OPENING"||state.gateRaw==="CLOSING"||state.gateRaw==="MOVING")?"warn":"unknown");
  setText("controlUpdated",state.gateAt?new Date(state.gateAt).toLocaleTimeString("pt-BR"):"—");
  // Sensor HC-SR04
  const fresh=sensorFresh();let sText="Sem leitura",sKind="unknown",sTime="Aguardando leitura";
  if(state.sensorAt!==null){
    if(fresh&&state.distanceValid){sText=`${state.distance.toFixed(1)} cm`;sKind="good";sTime=`Leitura ${fmtAge(now-state.sensorLiveAt)}`}
    else if(fresh){sText="Sem eco (distância desconhecida)";sKind="warn";sTime=`Leitura ${fmtAge(now-state.sensorLiveAt)}`}
    else if(live){sText="Sensor sem resposta";sKind="danger";sTime=`Última leitura ${fmtAge(now-state.sensorAt)}`}
    else{sText="Sem leitura";sTime=`Última leitura ${fmtAge(now-state.sensorAt)} (desatualizada)`}
  }
  setText("motionState",sText);setText("monitorMotion",sText);setText("motionTime",sTime);setText("monitorMotionTime",state.sensorAt?new Date(state.sensorAt).toLocaleTimeString("pt-BR"):"—");
  setText("sensorChipText",sText);setDot("sensorChipDot",sKind);
  // LEDs (só mostram ligado/desligado enquanto o ESP32 estiver ao vivo)
  const ledTxt=(v,t)=>topicLive(t)&&v!==null?(v?"Ligado":"Desligado"):"Desconhecido";
  const ledDet=(v,at,t)=>v===null?"Nenhum estado recebido":topicLive(t)?`Estado físico reportado ${fmtAge(now-at)}`:`Último: ${v?"ligado":"desligado"} (${fmtAge(now-at)}) — ESP32 sem comunicação`;
  setText("greenState",ledTxt(state.green,TOPICS.green));setText("redState",ledTxt(state.red,TOPICS.red));setText("monitorGreen",ledTxt(state.green,TOPICS.green));setText("monitorRed",ledTxt(state.red,TOPICS.red));
  setText("greenDetail",ledDet(state.green,state.greenAt,TOPICS.green));setText("redDetail",ledDet(state.red,state.redAt,TOPICS.red));
  ["greenLamp","greenLamp2"].forEach(id=>$(id)?.classList.toggle("on",topicLive(TOPICS.green)&&state.green===true));["redLamp","redLamp2"].forEach(id=>$(id)?.classList.toggle("on",topicLive(TOPICS.red)&&state.red===true));
  let lText="Desconhecidos",lKind="unknown";
  if(topicLive(TOPICS.green)&&topicLive(TOPICS.red)&&state.green!==null&&state.red!==null){if(state.green&&!state.red){lText="Verde ligado";lKind="good"}else if(state.red&&!state.green){lText="Vermelho ligado";lKind="danger"}else if(state.green&&state.red){lText="Ambos ligados";lKind="warn"}else{lText="Ambos desligados";lKind="warn"}}
  setText("ledChipText",lText);setDot("ledChipDot",lKind);
  // Modo (automático/manual)
  const modeLabel=modeLive&&state.mode?(state.mode==="AUTO"?"Automático":"Manual"):"Desconhecido";
  setText("modeChipText",modeLabel);setDot("modeChipDot",modeLive&&state.mode?(state.mode==="AUTO"?"good":"warn"):"unknown");
  setText("modeBtn",modeLive&&state.mode?`⟳ Modo ${modeLabel} — tocar para mudar`:"⟳ Modo: aguardando o ESP32");
  setText("autoModeTag",modeLive&&state.mode?`MODO ${modeLabel.toUpperCase()}`:"MODO DESCONHECIDO");
  const tg=$("automationToggle");if(tg){tg.checked=modeLive&&state.mode==="AUTO";tg.disabled=!commandReady()||!modeLive}
  setText("automationStatus",modeLive&&state.mode?(state.mode==="AUTO"?"Automático: detecta a aproximação, abre e fecha após 5 segundos sem aproximação (maquete).":"Manual: abra pelo app. Feche após 5 segundos sem aproximação (maquete)."):"Modo desconhecido: aguardando o ESP32.");
  document.querySelectorAll('[data-command="OPEN"]').forEach(b=>{b.disabled=!commandReady()});
  if($("modeBtn"))$("modeBtn").disabled=!commandReady()||!modeLive;
  // ESP32
  const ev=espView();setText("espState",ev.text);setText("espChipText",ev.text);setText("lastSeen",ev.detail);setText("mqttEspStatus",ev.text);setDot("espChipDot",ev.kind);
  setText("deviceCount",live?"1":"0");
  renderSafety();renderDiag();
}
function renderDiag(){
  const body=$("diagRows");if(!body)return;const now=Date.now();
  body.innerHTML=SUBSCRIPTIONS.map(t=>{
    const s=topicStats[t];let when="—",sit="Nunca recebido nesta sessão",kind="danger";
    if(s){when=`${new Date(s.at).toLocaleTimeString("pt-BR")} (${fmtAge(now-s.at)})`;
      if(s.liveAt){const age=now-s.liveAt;const limit=t===TOPICS.motion?TIMING.sensorFreshMs:t===TOPICS.esp?TIMING.espLiveMs:null;
        if(limit!==null&&age>limit){sit="Sem atualização recente";kind="warn"}else{sit="Recebido ao vivo";kind="good"}}
      else{sit="Só valor retido do broker (pode ser antigo)";kind="warn"}}
    return `<tr><td><code>${esc(t)}</code></td><td>${esc(when)}</td><td><span class="event-kind ${kind}">${esc(sit)}</span></td></tr>`}).join("");
  let summary;
  if(!brokerUp)summary="Broker desconectado";
  else if(state.lastLive===null)summary="Broker OK · nenhuma mensagem ao vivo do ESP32";
  else if(isLive())summary=state.espSession?"Broker OK · ESP32 comunicando":"ESP32 comunicando · atualize o firmware para habilitar comandos";
  else summary="Broker OK · ESP32 parou de enviar";
  setText("diagSummary",summary);
  setText("commandDiag",commandDiagText());
}
function commandDiagText(){
  if(!pending)return "Nenhum comando enviado nesta sessão.";
  const base=`Comando ${pending.command} enviado às ${new Date(pending.sentAt).toLocaleTimeString("pt-BR")}`;
  if(pending.status==="waiting")return `${base}. Aguardando resultado do ESP32...`;
  if(pending.status==="ack")return `${base}. ESP32 aceitou o comando em ${pending.ackMs} ms${pending.detail?` (${pending.detail})`:""}.`;
  if(pending.status==="rejected")return `${base}. ESP32 recebeu e RECUSOU: ${pending.detail||"sem motivo informado"}.`;
  if(pending.status==="interrupted")return `${base}. Conexão interrompida; confirme o estado antes de tentar novamente.`;
  if(pending.status==="failed")return `${base}. Falha ao publicar no broker: ${pending.detail}.`;
  return `${base}. SEM confirmação do ESP32 em ${TIMING.commandAckMs/1000}s: Não foi possível confirmar a execução. Verifique se o ESP32 está online e inscrito em ${TOPICS.command}.`;
}

/* ---------- Monitor de mensagens ---------- */
function recordMessage(direction,topic,payload,retained=false){
  const row={when:time(),direction:retained?`${direction} (retido)`:direction,topic,payload};messages.unshift(row);if(messages.length>100)messages.pop();setText("messageCount",`${messages.length} mensagens`);
  if($("messageRows"))$("messageRows").innerHTML=messages.slice(0,25).map(m=>`<tr><td>${esc(m.when)}</td><td>${esc(m.topic)}</td><td><code>${esc(m.direction==="RECEBIDO"?"":m.direction+" · ")}${esc(m.payload)}</code></td></tr>`).join("");
  if($("mqttRows"))$("mqttRows").innerHTML=messages.slice(0,50).map(m=>`<tr><td>${esc(m.when)}</td><td>${esc(m.direction)}</td><td>${esc(m.topic)}</td><td><code>${esc(m.payload)}</code></td></tr>`).join("");
  setText("mqttLastMessage",row.when);
}

/* ---------- Comandos pendentes (confirmação do ESP32) ---------- */
function startPending(command,id,session){
  if(pending)clearTimeout(pending.timer);
  pending={command,id,session,sentAt:Date.now(),status:"waiting",detail:"",ackMs:null,timer:setTimeout(()=>{
    if(pending&&pending.status==="waiting"){pending.status="noack";addEvent("Comando sem confirmação","ESP32",`${pending.command}: o ESP32 não respondeu em ${TIMING.commandAckMs/1000}s`,"danger");setText("commandFeedback",commandDiagText());toast("O ESP32 não confirmou o comando.");render()}
  },TIMING.commandAckMs)};
}
function resolvePending(status,detail){
  if(!pending||pending.status!=="waiting")return;
  clearTimeout(pending.timer);pending.status=status;pending.detail=detail||"";pending.ackMs=Date.now()-pending.sentAt;
  setText("commandFeedback",commandDiagText());
}

/* ---------- Tratamento das mensagens recebidas ---------- */
function handleMessage(topic,raw,packet){
  const retained=!!(packet&&packet.retain),now=Date.now();
  if(!SUBSCRIPTIONS.includes(topic))return;
  const data=parsePayload(raw);
  const prev=topicStats[topic]||{count:0,liveAt:null};
  topicStats[topic]={at:now,retained,count:prev.count+1,liveAt:retained?prev.liveAt:now,payload:raw};
  if(retained&&prev.liveAt!==null){recordMessage("RECEBIDO",topic,raw,true);return;}
  let bad=null;

  if(topic===TOPICS.gate){
    const g=parseGate(data);
    if(g.code==="UNKNOWN"&&String(raw).trim()!==""&&!/unknown/i.test(String(raw)))bad="estado da cancela não reconhecido";
    const changed=g.code!==state.gateRaw;state.gate=g.label;state.gateRaw=g.code;state.gateAt=now;
    if(changed)addEvent("Estado da cancela","Cancela",`Estado reportado: ${g.label}`,g.code==="ERROR"?"danger":"info");

  }
  else if(topic===TOPICS.motion){
    const r=parseDistance(data);
    if(r===null)bad="payload do sensor não reconhecido (esperado número ou JSON com distance_cm)";
    else{const wasValid=state.distanceValid;state.distance=r.distance;state.distanceValid=r.valid;state.sensorAt=now;if(!retained)state.sensorLiveAt=now;
      if(wasValid!==null&&wasValid!==r.valid)addEvent("Leitura do sensor","HC-SR04",r.valid?"Leitura retomada":"Sem eco: objeto fora de alcance ou sensor desconectado",r.valid?"good":"warn")}
  }
  else if(topic===TOPICS.green||topic===TOPICS.red){
    const isGreen=topic===TOPICS.green,v=parseLed(data);
    if(v===null)bad="estado do LED não reconhecido";
    else{const key=isGreen?"green":"red",old=state[key];state[key]=v;state[key+"At"]=now;if(old!==v)addEvent(isGreen?"Estado do LED verde":"Estado do LED vermelho",isGreen?"LED verde":"LED vermelho",v?"Ligado":"Desligado")}
  }
  else if(topic===TOPICS.esp){
    const s=parseEspStatus(data);
    if(s.info?.ip) try{localStorage.setItem("ifpa-esp32-ip", s.info.ip)}catch{}
    if(s.online===null)bad="status do ESP32 não reconhecido";
    else{const old=state.esp;state.esp=s.online;
      if(s.online){
        state.espInfo=s.info;
        if(!retained){
          if(state.espSession!==s.info.session){
            if(pending?.status==="waiting")resolvePending("interrupted","sessão do ESP32 mudou");
            for(const t of SUBSCRIPTIONS)if(t!==TOPICS.esp&&topicStats[t])topicStats[t].liveAt=null;
            state.sensorLiveAt=null;
          }
          state.espSession=s.info.session;state.lastLive=now;
        }
      }else{
        state.lastLive=null;state.espSession=null;state.sensorLiveAt=null;
        if(pending?.status==="waiting")resolvePending("interrupted","ESP32 offline");
      }
      if(old!==s.online)addEvent("Status do ESP32","ESP32",s.online?"Online":"Offline",s.online?"good":"danger")}
  }
  else if(topic===TOPICS.safety){
    const prevState=state.safety.state;state.safety=parseSafety(data);
    if(prevState!==state.safety.state)addEvent("Estado de segurança","Proteção",state.safety.state==="free"?"Área livre confirmada":state.safety.state==="obstacle"?"Obstáculo detectado":state.safety.state==="fault"?"Falha no sensor":"Proteção não confirmada",state.safety.state==="free"?"good":"danger");
  }
  else if(topic===TOPICS.mode){
    const m=parseMode(data);
    if(m===null)bad="modo não reconhecido (esperado AUTO ou MANUAL)";
    else{const old=state.mode;state.mode=m;state.modeAt=now;if(old!==m)addEvent("Modo de operação","ESP32",m==="AUTO"?"Automático":"Manual","info");
}
  }
  else if(topic===TOPICS.events){
    const e=parseEvent(data),n=e.name.toLowerCase();
    addEvent("Evento do dispositivo","ESP32",e.text,/fault|falha|reject|abort|error/.test(n)?"danger":/connected|ready|auto_/.test(n)?"good":"info");
    const result=matchResult(pending,e,retained);if(result)resolvePending(result,e.text);
  }
  // Somente heartbeat válido ao vivo confirma a sessão atual. Payload inválido não renova validade.
  if(bad)topicStats[topic].liveAt=prev.liveAt;
  if(bad){recordMessage("ERRO",topic,`${bad}: ${raw}`,false);addEvent("Payload inválido","Dashboard",`${topic}: ${bad}`,"warn")}
  recordMessage("RECEBIDO",topic,raw,retained);
  render();
}

/* ---------- Conexão com o broker ---------- */
function setConnection(connected,label){
  brokerUp=connected;
  ["topConnection","sideConnection","mqttStatus","mqttChipText"].forEach(id=>setText(id,label));
  const l=label.toLowerCase();const kind=connected?"good":(l.includes("conectando")||l.includes("reconectando"))?"warn":"danger";setDot("mqttChipDot",kind);
  const color=connected?"var(--green)":kind==="warn"?"var(--amber)":"#e5231b";
  if($("topDot"))$("topDot").style.background=color;if($("sideDot"))$("sideDot").style.background=color;
  $("sideDot")?.parentElement.classList.toggle("connected",connected);$("topDot")?.parentElement.classList.toggle("connected",connected);
  setText("modeTag",connected?"BROKER CONECTADO":"AGUARDANDO MQTT");setText("mqttConnectedAt",connected?stamp():"—");
  render();
}
function resetSession() {
  if(pending?.status==="waiting")resolvePending("interrupted","conexão interrompida");
  Object.assign(state,defaultState());
  for(const t of Object.keys(topicStats))delete topicStats[t];
}
function connectMQTT(config){
  const attempt=++connectionAttempt;
  const old=client;client=null;
  if(old)try{old.end(true)}catch{}
  resetSession();
  let url;
  try{url=brokerURL(config,location.protocol==="https:")}catch(e){setConnection(false,"Erro de configuração");toast(e.message);return}
  if(!window.mqtt?.connect){setConnection(false,"Biblioteca MQTT indisponível");toast("Recarregue o site para carregar o MQTT.js local.");return}
  setConnection(false,"Conectando...");
  try{
    const actualId=clientId(config.clientId);
    const c=window.mqtt.connect(url,{clientId:actualId,username:config.username||undefined,password:config.password||undefined,keepalive:Number(config.keepalive),protocolVersion:4,clean:true,reconnectPeriod:5000,connectTimeout:10000,resubscribe:false,queueQoSZero:false});
    client=c;
    const active=()=>client===c&&connectionAttempt===attempt;
    let errorLabel="";
    c.on("connect",()=>{
      if(!active())return;
      resetSession();errorLabel="";setConnection(false,"Assinando tópicos...");
      c.subscribe(SUBSCRIPTIONS,{qos:Number(config.qos)||0},(err,granted)=>{
        if(!active())return;
        const denied=(granted||[]).filter(g=>g.qos>2);
        if(err||denied.length||!granted||granted.length!==SUBSCRIPTIONS.length){
          errorLabel="Assinatura MQTT negada";setConnection(false,errorLabel);
          recordMessage("ERRO","broker",err?.message||("Confira ACL para: "+denied.map(g=>g.topic).join(", ")));return;
        }
        setConnection(true,"Conectado");
        toast("Broker conectado. Aguardando heartbeat do ESP32.");
        addEvent("Broker conectado","MQTT",url+" · "+actualId,"good");
      });
    });
    c.on("reconnect",()=>{if(active()){resetSession();errorLabel="";setConnection(false,"Reconectando...")}});
    c.on("close",()=>{if(active()){resetSession();setConnection(false,errorLabel||"Desconectado")}});
    c.on("offline",()=>{if(active()){resetSession();setConnection(false,errorLabel||"Offline")}});
    c.on("error",err=>{if(!active())return;errorLabel="Erro MQTT";setConnection(false,errorLabel);recordMessage("ERRO","broker",err.message);toast("Falha MQTT: "+err.message)});
    c.on("message",(topic,payload,packet)=>{if(active()&&c.connected)handleMessage(topic,payload.toString(),packet)});
  }catch(e){setConnection(false,"Erro de configuração");recordMessage("ERRO","broker",e.message);toast(e.message)}
}
function publishCommand(command){
  if(command==="CLOSE"&&!closeAllowed()){toast("Aguarde a cancela aberta e 5 segundos sem aproximação.");addEvent("Fechamento aguardando","Dashboard","O ESP32 ainda não autorizou o fechamento da maquete","warn");return}
  if(!client||!client.connected||!commandReady()){toast("Aguarde a comunicação ao vivo do ESP32 e a conclusão do comando anterior.");return}
  const c=client, body=makeCommand(command,state.espSession,state.espInfo.uptime_s+Math.floor((Date.now()-state.lastLive)/1000)),payload=JSON.stringify(body);
  startPending(command,body.request_id,body.session);render();
  c.publish(TOPICS.command,payload,{qos:1,retain:false},err=>{
    if(c!==client||pending?.id!==body.request_id)return;
    const label={OPEN:"ABRIR",CLOSE:"FECHAR",AUTO:"modo AUTOMÁTICO",MANUAL:"modo MANUAL"}[command]||command;
    if(err)resolvePending("failed",err.message);
    setText("commandFeedback",commandDiagText());
    recordMessage(err?"ERRO":"ENVIADO",TOPICS.command,err?`${err.message} — ${payload}`:payload);
    addEvent(err?"Falha no comando":"Comando enviado","Dashboard",err?`Falha ao publicar: ${err.message}`:`${label} publicado em ${TOPICS.command}`,err?"danger":"info");
    render();
  });
}

/* ---------- Formulário, navegação e demais controles (comportamento original preservado) ---------- */
function readConfig(){return {host:$("host").value.trim(),port:String($("port").value).trim(),protocol:$("protocol").value,path:$("path").value.trim()||"/mqtt",clientId:$("clientId").value.trim(),username:$("username").value,password:$("password").value,keepalive:$("keepalive").value,qos:$("qos").value}}
function validConfig(c){try{brokerURL(c,location.protocol==="https:");return true}catch(e){toast(e.message);return false}}
function closeSidebar(){
  $("sidebar").classList.remove("open");$("sidebarBackdrop").classList.remove("visible");
  $("menuBtn").setAttribute("aria-expanded","false");$("menuBtn").setAttribute("aria-label","Abrir menu de navegação");
}
function toggleSidebar(){
  const open=$("sidebar").classList.toggle("open");$("sidebarBackdrop").classList.toggle("visible",open);
  $("menuBtn").setAttribute("aria-expanded",String(open));$("menuBtn").setAttribute("aria-label",open?"Fechar menu de navegação":"Abrir menu de navegação");
}
function navigate(page){
  const target=$("page-"+page);if(!target)return;
  document.querySelectorAll(".page").forEach(p=>p.classList.toggle("active",p===target));
  document.querySelectorAll(".nav-link").forEach(b=>b.classList.toggle("active",b.dataset.page===page));
  $("pageTitle").textContent=titles[page]||"Projeto IoT";closeSidebar();window.scrollTo({top:0,behavior:"smooth"});
}
document.querySelectorAll(".nav-link").forEach(btn=>btn.addEventListener("click",()=>navigate(btn.dataset.page)));
document.querySelectorAll("[data-goto]").forEach(btn=>btn.addEventListener("click",()=>navigate(btn.dataset.goto)));

// Abre a interface local do ESP32 usando o IP publicado em esp32/status.
const espPanelButton = $("openEspPanel");
if (espPanelButton) espPanelButton.addEventListener("click", () => {
  const remembered = localStorage.getItem("ifpa-esp32-ip") || "";
  const reported = state.espInfo?.ip || remembered;
  const entered = reported || prompt("IP do ESP32 na rede Wi-Fi (ex.: 192.168.1.50):", "");
  if (!entered) { toast("Conecte o dashboard ao MQTT para receber o IP do ESP32 ou informe o IP manualmente."); return; }
  const clean = String(entered).trim().replace(/^https?:\/\//i, "").replace(/\/$/, "");
  if (!/^(?:\d{1,3}\.){3}\d{1,3}$/.test(clean)) { toast("IP inválido. Confira o endereço recebido pelo ESP32."); return; }
  localStorage.setItem("ifpa-esp32-ip", clean);
  window.open(`http://${clean}/`, "_blank", "noopener,noreferrer");
});
$("menuBtn").addEventListener("click",toggleSidebar);
$("sidebarBackdrop").addEventListener("click",closeSidebar);
document.addEventListener("keydown",e=>{if(e.key==="Escape")closeSidebar()});
document.querySelectorAll("[data-command]").forEach(b=>b.addEventListener("click",()=>publishCommand(b.dataset.command)));
$("mqttForm").addEventListener("submit",e=>{e.preventDefault();const c=readConfig();if(validConfig(c))connectMQTT(c)});
$("testConnection").addEventListener("click",()=>{const c=readConfig();if(validConfig(c)){connectMQTT(c);toast("Teste iniciado. Confira o estado e o diagnóstico de comunicação.")}});
$("disconnectBtn").addEventListener("click",()=>{++connectionAttempt;const old=client;client=null;if(old)old.end(true);resetSession();setConnection(false,"Desconectado");addEvent("Broker desconectado","MQTT","Desconexão solicitada","warn")});
$("saveConfig").addEventListener("click",()=>{const c=readConfig();delete c.password;localStorage.setItem("ifpa-mqtt-config",JSON.stringify(c));toast("Parâmetros sem senha salvos neste navegador.")});
$("clearMessages").addEventListener("click",()=>{messages.length=0;recordMessage("SISTEMA","visualização","Lista limpa")});
$("clearHistory").addEventListener("click",()=>{if(confirm("Limpar o histórico desta sessão?")){events.length=0;renderEvents()}});
$("historySearch").addEventListener("input",e=>{const q=e.target.value.toLowerCase();const filtered=events.filter(x=>JSON.stringify(x).toLowerCase().includes(q));$("historyRows").innerHTML=filtered.length?filtered.map(eventRow).join(""):'<tr><td colspan="4" class="empty">Nenhum resultado.</td></tr>'});
$("automationToggle").addEventListener("change",e=>{publishCommand(e.target.checked?"AUTO":"MANUAL");render()});
$("modeBtn").addEventListener("click",()=>{if(!commandReady()||!topicLive(TOPICS.mode)||!state.mode){toast("Aguardando o ESP32 informar o modo atual.");return}publishCommand(state.mode==="AUTO"?"MANUAL":"AUTO")});
$("resetUi").addEventListener("click",()=>{if(confirm("Restaurar os parâmetros visuais?")){localStorage.removeItem("ifpa-mqtt-config");location.reload()}});
$("topicList").innerHTML=SUBSCRIPTIONS.map(t=>`<div class="topic">${esc(t)}</div>`).join("");

// Valores padrão do broker (sem credenciais) e, por cima, o que o usuário salvou neste navegador.
Object.entries(BROKER_DEFAULTS).forEach(([k,v])=>{if($(k))$(k).value=v});
try {
  const saved=JSON.parse(localStorage.getItem("ifpa-mqtt-config")||"{}");
  // Migra o endereço antigo do EMQX, pois esta equipe usa HiveMQ público.
  if(saved.host==="e5a11b91.aka.us-east-1.emqxsl.com"){
    Object.assign(saved,BROKER_DEFAULTS,{username:""});
  }
  if(saved.host==="broker.hivemq.com"&&(saved.protocol!=="ws"||location.protocol==="https:")){
    Object.assign(saved,{port:8884,protocol:"wss",path:"/mqtt",username:""});
  }
  ["host","port","protocol","path","clientId","username","keepalive","qos"].forEach(k=>{if(saved[k]!==undefined&&saved[k]!=="")$(k).value=saved[k]});
}catch{}
setInterval(()=>$("clock").textContent=stamp(),1000);$("clock").textContent=stamp();
// Relógio de validade: reavalia a cada segundo o que ainda está "ao vivo" e o que ficou desatualizado.
setInterval(render,TIMING.watchdogMs);
render();renderEvents();
// HiveMQ público não exige credenciais; conexão automática com o perfil padrão.
const initialConfig=readConfig();
if(initialConfig.host==="broker.hivemq.com"&&!initialConfig.username&&!initialConfig.password&&validConfig(initialConfig))connectMQTT(initialConfig);
