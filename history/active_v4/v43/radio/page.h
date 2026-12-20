#pragma once
const char PAGE[] PROGMEM=R"HTML(<!doctype html><html lang="zh"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>水杯跟踪</title>
<style>body{background:#102b30;color:#e9fbf8;font:16px system-ui;margin:20px auto;max-width:520px;text-align:center}canvas{width:min(65vw,285px);border-radius:14px;background:#193c42}button{font:inherit;padding:12px;border-radius:10px;border:0;margin:4px;background:#a3f1ce;color:#142c2a}small{color:#b9ced0}#stop{background:#ffbb96}</style>
<small>XIAO ESP32S3　/　OV7725 · V4.3</small><h2 id="state">连接中</h2><canvas width="360" height="480"></canvas><p id="fps" style="font-variant-numeric:tabular-nums;color:#a3f1ce">等待首帧</p><p id="info"></p>
<button onclick="cmd('T')">记住杯子</button><button onclick="cmd('A')">追加</button><button onclick="cmd('H')">回中</button><br>
<button onclick="cmd('3')">搜索并跟踪</button><button id="stop" onclick="cmd('X')">停止</button><p><button onclick="cmd('B')">允许 BLE 控制 60 秒</button></p><p id="msg"></p>
<script>
const $=id=>document.getElementById(id),g=document.querySelector('canvas').getContext('2d');
async function cmd(c){
 try{let res=await fetch('/cmd?c='+c,{method:'POST',headers:{'X-Cup':'3'}});$('msg').textContent=res.ok?(c==='B'?'已开放附近 BLE 控制 60 秒':'已提交，请观察画面'):res.status===503?'相机离线或忙':'指令失败 '+res.status}catch{$('msg').textContent='发送失败'}}
let ws=null, retry=0, last=0, frames=0, since=0, rate='…';
const t=document.createElement('canvas'),ctx=t.getContext('2d');
let pixels;
function draw(b){
 const v=new DataView(b), a=new Uint8Array(b,8,30), raw=new Uint8Array(b,38);
 const w=b.byteLength===9638?60:30,h=w*4/3;
 if(!pixels||t.width!==w){t.width=w;t.height=h;pixels=ctx.createImageData(w,h)}
 g.imageSmoothingEnabled=false;
 for(let i=0;i<w*h;i++){
 let p=(raw[2*i]<<8)|raw[2*i+1],d=4*i;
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
 $('fps').textContent='手机 '+rate+' FPS · 接收 '+(rx?(rx/10).toFixed(1):'…')+' FPS · 往返 '+(rtt||'…')+' ms';
 $('info').textContent='指令 '+a[25]+'° · 匹配 '+a[5]+' · 模板 '+a[3]+'/3';
}
function connect(){
 clearTimeout(retry);if(document.hidden)return;
 const s=ws=new WebSocket('ws://'+location.host+'/live');s.binaryType='arraybuffer';
 last=since=performance.now();frames=0;rate='…';
 s.onmessage=e=>{
  if(ws!==s)return;
  const b=e.data;
  if(!(b instanceof ArrayBuffer)||![9638,2438].includes(b.byteLength)){s.close(4002);return}
  requestAnimationFrame(()=>{
   if(ws!==s||s.readyState!==1)return;
   try{draw(b);last=performance.now();s.send(b.slice(0,4))}
   catch(err){$('msg').textContent='绘制失败 '+err.message;s.close(4003)}
  });
 };
 s.onclose=()=>{if(ws!==s)return;ws=null;$('state').textContent='画面暂停 · 正在重连';$('fps').textContent='等待新帧';retry=setTimeout(connect,700)};
 s.onerror=()=>s.close();
}
document.addEventListener('visibilitychange',()=>{
 if(document.hidden){clearTimeout(retry);const old=ws;ws=null;if(old)old.close()}
 else if(!ws)connect();
});
setInterval(()=>{
 if(!ws||document.hidden)return;
 let dt=performance.now()-last;
 if(dt>2200){$('state').textContent='画面暂停 · 等待新帧';$('fps').textContent='手机 0 FPS'}
 if(dt>5000){let old=ws;ws=null;old.close();connect()}
},500);
connect();
</script></html>)HTML";
