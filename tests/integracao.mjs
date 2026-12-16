import assert from "node:assert/strict";
import { EventEmitter } from "node:events";
import { TOPICS, SUBSCRIPTIONS } from "../js/config.js";
const elements = new Map();
const nodes=(id)=>{
 if(!elements.has(id))elements.set(id,{id,textContent:"",innerHTML:"",value:"",checked:false,disabled:false,
 style:{},className:"",dataset:{},listeners:{},parentElement:{classList:{toggle(){}}},
 classList:{add(){},remove(){},toggle(){}},addEventListener(n,f){this.listeners[n]=f},setAttribute(){}});
 return elements.get(id);
};
const open=nodes("open-test"),close=nodes("close-test");
open.dataset.command="OPEN";close.dataset.command="CLOSE";
globalThis.document={getElementById:nodes,querySelectorAll(sel){
 if(sel==='[data-command="OPEN"]')return[open];
 if(sel==='[data-command="CLOSE"]')return[close];
 if(sel==='[data-command]')return[open,close];
 return[];
},addEventListener(){}};
globalThis.location={protocol:"https:"};globalThis.localStorage={getItem(){return null},setItem(){},removeItem(){}};
globalThis.setInterval=()=>0;
class FakeClient extends EventEmitter{
 connected=true;
 subscribe(t,o,cb){this.subs=t;cb(null,t.map(topic=>({topic,qos:1})))}
 publish(topic,payload,opts,cb){this.last={topic,body:JSON.parse(payload),opts};cb(null)}
 end(){this.connected=false;this.emit("close")}
}
const clients=[];
globalThis.window={mqtt:{connect(url,opts){const c=new FakeClient();c.url=url;c.opts=opts;clients.push(c);return c}},scrollTo(){}};
await import("../js/app.js");
assert.equal(clients.length,1);
let c=clients[0];
assert.equal(c.url,"wss://broker.hivemq.com:8884/mqtt");
c.emit("connect");
assert.deepEqual(c.subs,SUBSCRIPTIONS);
function send(t,p,ret=false,client=c){client.emit("message",t,Buffer.from(JSON.stringify(p)),{retain:ret})}
const session="ABCDEF1234567890-00000001";
const hb={online:true,session,uptime_s:100,fw:"2.4.0"};
assert.equal(open.disabled,true);
send(TOPICS.esp,hb,true);assert.equal(open.disabled,true);
send(TOPICS.esp,hb);assert.equal(open.disabled,false);assert.equal(close.disabled,true);
send(TOPICS.gate,{state:"CLOSED"});assert.equal(nodes("gateState").textContent,"Fechada");
send(TOPICS.mode,{mode:"MANUAL"});
send(TOPICS.motion,{distance_cm:23.4,valid:true});
assert.equal(nodes("motionState").textContent,"23.4 cm");
open.listeners.click();assert.equal(c.last.topic,TOPICS.command);
assert.equal(c.last.opts.qos,1);assert.equal(c.last.opts.retain,false);assert.equal(c.last.body.session,session);
assert.equal(open.disabled,true);
send(TOPICS.gate,{state:"OPEN"});assert.equal(open.disabled,true); // mudança não é ACK
const result={event:"command_accepted",command:"OPEN",request_id:c.last.body.request_id,session};
send(TOPICS.events,{...result,request_id:"wrong"});assert.equal(open.disabled,true);
send(TOPICS.events,result,true);assert.equal(open.disabled,true);
send(TOPICS.events,result);assert.equal(open.disabled,false);
assert.match(nodes("commandFeedback").textContent,/aceitou/);
const ready={state:"demo_ready",demo_mode:true,sensor_installed:false,close_permitted:true,obstacle:false};
send(TOPICS.safety,ready,true);assert.equal(close.disabled,true);
send(TOPICS.safety,ready);assert.equal(close.disabled,false);
send(TOPICS.safety,{...ready,state:"obstacle",close_permitted:false,obstacle:true});assert.equal(close.disabled,true);
send(TOPICS.safety,{...ready,state:"demo_wait",close_permitted:false,obstacle:null});assert.equal(close.disabled,true);

send(TOPICS.esp,{online:false});assert.equal(open.disabled,true);assert.equal(close.disabled,true);
c.emit("close");assert.equal(nodes("mqttStatus").textContent,"Desconectado");
c.emit("reconnect");c.emit("connect");send(TOPICS.esp,{...hb,session:"ABCDEF1234567890-00000002"});
assert.equal(open.disabled,false);
nodes("mqttForm").listeners.submit({preventDefault(){}});
let next=clients[1];next.emit("connect");c.emit("close");assert.equal(nodes("mqttStatus").textContent,"Conectado");
assert.equal(open.disabled,true);
console.log("OK: conexão automática, telemetria, retenção, comando, ACK, offline e reconexão.");
