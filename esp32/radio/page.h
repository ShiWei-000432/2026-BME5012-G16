#pragma once
const char PAGE[] PROGMEM=R"HTML(<!doctype html><html lang="zh"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>水杯跟踪</title>
<style>body{background:#102b30;color:#e9fbf8;font:16px system-ui;margin:20px auto;max-width:520px;text-align:center}canvas{width:min(65vw,285px);border-radius:14px;background:#193c42}button{font:inherit;padding:12px;border-radius:10px;border:0;margin:4px;background:#a3f1ce;color:#142c2a}small{color:#b9ced0}#stop{background:#ffbb96}</style>
<small>XIAO ESP32S3　/　OV7725 · V4.4.1</small><h2 id="state">连接中</h2><canvas width="360" height="480"></canvas><p id="fps" style="font-variant-numeric:tabular-nums;color:#a3f1ce">等待首帧</p><p id="info"></p>
<button onclick="cmd('T')">记住杯子</button><button onclick="cmd('A')">追加</button><button onclick="cmd('H')">回中</button><br>
<button onclick="cmd('3')">搜索并跟踪</button><button id="stop" onclick="cmd('X')">停止</button><p><button onclick="cmd('B')">允许 BLE 控制 60 秒</button></p><p id="msg"></p><p id="network" style="color:#a3f1ce">正在检查热点</p><small id="health"></small>
<script>
const $=id=>document.getElementById(id),g=document.querySelector('canvas').getContext('2d');
async function cmd(c){
 try{let res=await fetch('/cmd?c='+c,{method:'POST',headers:{'X-Cup':'3'}});$('msg').textContent=res.ok?(c==='B'?'已开放附近 BLE 控制 60 秒':'已提交，请观察画面'):res.status===503?'相机离线或忙':'指令失败 '+res.status}catch{$('msg').textContent='发送失败'}}
let ws=null, retry=0, last=0, frames=0, since=0, rate='…';
const t=document.createElement('canvas'),ctx=t.getContext('2d');
let pixels;
function draw(b){
 const v=new DataView(b), a=new Uint8Array(b,8,30), raw=new Uint8Array(b,38);
 const w=b.byteLength===4838?60:30,h=w*4/3;
 if(!pixels||t.width!==w){t.width=w;t.height=h;pixels=ctx.createImageData(w,h)}
 g.imageSmoothingEnabled=false;
 for(let i=0;i<w*h;i++){
 let d=4*i;
 if(w===60){const v=raw[i];pixels.data[d]=(v>>5)*255/7;pixels.data[d+1]=((v>>2)&7)*255/7;pixels.data[d+2]=(v&3)*85;pixels.data[d+3]=255;continue}
 let p=(raw[2*i]<<8)|raw[2*i+1];
 pixels.data[d]=(p>>11)*255/31;pixels.data[d+1]=((p>>5)&63)*255/63;pixels.data[d+2]=(p&31)*255/31;pixels.data[d+3]=255;
 }
 ctx.putImageData(pixels,0,0);g.drawImage(t,0,0,360,480);
 g.lineWidth=2;g.strokeStyle='#69ffce';g.strokeRect(120,132,120,240);
 if(a[3]&&a[5]>=45){g.strokeStyle=a[26]&&a[4]!=8?'#35caff':'#ffa842';g.strokeRect(a[7]*6,a[8]*6,a[9]*6,a[9]*12)}
 $('state').textContent=['就绪','已记住','已确认','未找到','对比度不足','模板已满','调整中','居中跟踪','暂时丢失','重新搜索','到达边界'][a[4]]||'搜索中';
 if(a[1]&&a[4]==0)$('state').textContent='搜索中';
 const now=performance.now();frames++;
 if(now-since>=2000){rate=(frames*1000/(now-since)).toFixed(1);frames=0;since=now}
 const rx=v.getUint16(4,true),rtt=v.getUint16(6,true);
 $('fps').textContent='手机 '+rate+' FPS · 接收 '+(rx?(rx/10).toFixed(1):'…')+' FPS · 往返 '+(rtt||'…')+' ms · '+mode;
 $('info').textContent='指令 '+a[25]+'° · 匹配 '+a[5]+' · 模板 '+a[3]+'/3';
}
let failures=0,healthTimer=0;
let mode='WS',epoch=0,previous=-1;
async function request(path,method){
 const ctl=new AbortController(),timer=setTimeout(()=>ctl.abort(),2400);
 try{
  const r=await fetch(path,{method,headers:{'X-Cup':'3'},cache:'no-store',signal:ctl.signal});
  if(!r.ok)throw Error('HTTP '+r.status);
  return await r.arrayBuffer();
 }finally{clearTimeout(timer)}
}
function stopLink(){
 ++epoch;clearTimeout(retry);let old=ws;ws=null;if(old)old.close();
}
function fallback(){
 stopLink();mode='HTTP';last=performance.now();since=performance.now();frames=0;rate='…';previous=-1;
 $('msg').textContent='正在使用 HTTP 备用预览';
 poll(epoch);
}
async function poll(e){
 if(document.hidden||epoch!==e)return;
 try{
  const b=await request('/frame','GET');if(epoch!==e)return;
  if(![4838,2438].includes(b.byteLength))throw Error('帧长度异常');
  let id=new DataView(b).getUint32(0,true);
  if(id!==previous){failures=0;draw(b);last=performance.now();previous=id}
 }catch(err){if(epoch===e){failures++;$('state').textContent='预览暂停 · '+err.message}}
 if(e===epoch)retry=setTimeout(()=>poll(e),failures?Math.min(2000,300*failures):95);
}
function connect(){
 stopLink();if(document.hidden)return;
 mode='WS';last=since=performance.now();frames=0;rate='…';
 const s=ws=new WebSocket('ws://'+location.hostname+':81/live');s.binaryType='arraybuffer';
 let rendered=false;
 s.onopen=async()=>{
  if(ws!==s)return;
  try{
   const b=await request('/open','POST');
   if(b.byteLength!==16)throw Error('初始化失败');
   if(ws===s&&s.readyState===1)s.send(b)
  }catch(err){if(ws===s)fallback()}
 };
 s.onmessage=e=>{
  if(ws!==s)return;
  const b=e.data;
  if(!(b instanceof ArrayBuffer)||![4838,2438].includes(b.byteLength)){fallback();return}
  requestAnimationFrame(()=>{
   if(ws!==s||s.readyState!==1)return;
   try{draw(b);if(!rendered)$('msg').textContent='';failures=0;rendered=true;last=performance.now();s.send(b.slice(0,4))}
   catch(err){fallback()}
  });
 };
 s.onclose=()=>{if(ws!==s)return;if(!rendered){fallback();return}
  ws=null;$('state').textContent='正在重连';retry=setTimeout(connect,600)};
 s.onerror=()=>s.close();
}
window.addEventListener('online',()=>{if(!document.hidden&&(!ws||performance.now()-last>1500))connect()});
window.addEventListener('pageshow',e=>{if(e.persisted)connect()});
document.addEventListener('visibilitychange',()=>{if(document.hidden)stopLink();else connect()});
setInterval(()=>{
 if(document.hidden)return;
 if(performance.now()-last>3000){
  if(ws)fallback();
  else if(mode==='HTTP'&&performance.now()-last>5500)connect();
  else $('fps').textContent='手机 0 FPS · 等待相机';
 }
},500);
async function health(){
 if(!document.hidden)try{
  let [id,age,over,line,bad,up,down,joins,leaves,reason,retries,uptime]=JSON.parse(new TextDecoder().decode(await request('/health','GET')));
  $('network').textContent='热点在线 · 运行 '+uptime+' 秒 · 热点停止 '+down+' 次 · 设备离开 '+leaves+' 次'+(leaves?' · 原因码 '+reason:'')+' · 恢复尝试 '+retries;
  $('health').textContent='有效 '+id+' · 帧龄 '+age+' ms · 溢出 '+over+' · 线路错误 '+line+' · 坏帧 '+bad;
 }catch{$('network').textContent='诊断接口超时 · 等待恢复';$('health').textContent='诊断请求未响应'}
 setTimeout(health,3000);
}
connect();setTimeout(health,2500);
</script></html>)HTML";
