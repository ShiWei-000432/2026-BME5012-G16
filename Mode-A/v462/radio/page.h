#pragma once
static const char page46[]=R"HTML(<!doctype html>
<html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>G16 · 主动找杯</title>
<style>
*{box-sizing:border-box}body{margin:auto;padding:18px;background:#091619;color:#ebf5f4;font:15px system-ui;max-width:520px}header,footer,section{display:flex;align-items:center;justify-content:space-between;gap:8px}
header{color:#86d8c1;font:600 12px monospace;letter-spacing:1px}h1{font-size:23px;margin:12px 0}main{position:relative;width:min(100%,47vh);margin:auto}canvas{display:block;width:100%;aspect-ratio:3/4;background:#14282b;border-radius:14px;image-rendering:pixelated}#state{color:#ffcf86;font-size:13px}#state.live{color:#76ecd0}
#hint{position:absolute;inset:0;display:grid;place-items:center;background:#081317bc;border-radius:14px;text-align:center}#hint:empty{display:none}
section{margin:16px 0}article{background:#13292e;border-radius:12px;padding:10px;flex:1;color:#b7d0d0;font-size:12px}b{display:block;color:white;font:600 22px monospace;margin-top:4px}footer{color:#9ebaba;font:12px monospace}button{border:none;border-radius:8px;background:#245056;color:#ebffff;padding:10px 16px}
body{padding:14px 16px 86px}main{width:min(100%,28vh)}#box{position:absolute;border:2px solid #59ffae;pointer-events:none}#box.scan{border-color:#ffb64b}#box.learn{border-style:dashed}section{margin:9px 0}article{padding:8px}b{font-size:18px}
.row,nav{display:flex;gap:6px;margin:9px 0}button{min-height:40px;font-size:14px;padding:7px;flex:1}button:disabled{opacity:.42}nav button[aria-pressed=true],#start{background:#75e7be;color:#062622;font-weight:700}
#dock{position:fixed;bottom:0;left:50%;transform:translateX(-50%);width:min(100%,520px);padding:10px 16px calc(10px + env(safe-area-inset-bottom));background:#091619;display:flex;gap:8px;z-index:2}#dock button{min-height:48px}#start{flex:1.5}#stop{background:#b9303e;color:white;font-weight:bold}
#bins{display:grid;grid-template-columns:repeat(9,1fr);gap:4px;margin:8px 0;font:12px monospace;text-align:center}#bins div{background:#142c32;border-radius:6px;padding:5px 0;color:#abc6cc}#bins i{display:block;height:30px;background:linear-gradient(to top,#54c9aa var(--v),transparent var(--v));margin:3px 6px}#bins .here{outline:1px solid #fbc06e;color:#fbc06e}
#feedback{font-size:13px;color:#ffd593;min-height:19px}#status{font-weight:600;color:#78edc6}#details{font-size:13px;color:#b3caca}#retry{flex:none}h1{color:white;font:600 21px system-ui}small{color:#9ebaba}
</style>
<header>2026-BME5012-G16 <span>V4.6.2</span></header>
<footer><h1>主动找杯</h1><span id="state">正在连接</span></footer>
<main><canvas width="60" height="80"></canvas><div id="box" hidden></div><div id="hint">等待第一帧</div></main>
<div class="row"><span id="status">等待遥测</span>　<span id="details"></span></div>
<nav><button data-mode="1">随机搜索</button><button data-mode="2">固定扫描</button><button data-mode="3" aria-pressed="true">记忆引导</button></nav>
<div class="row"><button id="teach" disabled>学习水杯</button><button id="add" disabled>追加示范</button><button id="home" disabled>回中 90°</button></div>
<div id="feedback">将杯身放入虚线框，移开手后学习</div>
<small>空间记忆 · 本轮观察次数　橙框为采集方向</small>
<div id="bins"></div>
<section><article>手机 FPS<b id="fps">—</b></article><article>接收 FPS<b id="rx">—</b></article><article>往返 ms<b id="ms">—</b></article></section>
<footer><span id="size">OV7725 · HTTP</span><button id="retry">重新连接</button></footer>
<small>水平 70°–110° · 清空摇臂行程。离开页面会请求停止，返回后须手动启动。</small>
<div id="dock"><button id="start" disabled>搜索并跟踪</button><button id="stop">■ 停止</button></div>
<script>
const el=id=>document.getElementById(id),canvas=document.querySelector('canvas'),ctx=canvas.getContext('2d')
let last=null,stamp=0,times=[],job=null,timer,epoch=0,fails=0
const page=crypto.getRandomValues(new Uint32Array(1))[0]||1
let version=0,choice=3,active=0,count=0,pending=false,armed=false,runAt=0,opid=0
const modes=[...document.querySelectorAll('[data-mode]')]
const states=['待机','已学习','已找到','搜索超时','纹理不足','模板已满','正在居中','已居中','暂时丢失','重新搜索','角度触限']
const bins=Array.from({length:9},(_,i)=>{const d=document.createElement('div');d.innerHTML='<span>0</span><i></i>'+(70+i*5)+'°';el('bins').appendChild(d);return d})
function controls(){
 const blocked=active||pending||!version||last===null||performance.now()-stamp>800||document.hidden
 el('start').disabled=!!blocked||!count;el('teach').disabled=el('home').disabled=!!blocked
 el('add').disabled=!!blocked||count>=3||!count
 modes.forEach(b=>{b.disabled=!!(active||pending);b.setAttribute('aria-pressed',String(+b.dataset.mode===(active||choice)))})
}
function telemetry(t){
 active=t[1];count=t[3]
 if(armed&&!active&&performance.now()-runAt>1300)armed=false
 el('status').textContent=active&&t[4]===0?'搜索中':states[t[4]]||'未知'
 el('details').textContent=t[24]+'° → '+t[25]+'° · 分数 '+t[5]+' · 模板 '+count+'/3'
 bins.forEach((b,i)=>{const n=t[15+i];b.querySelector('span').textContent=n;b.style.setProperty('--v',Math.min(100,n*100/15)+'%');b.className=t[0]===i?'here':''})
 const box=el('box'),w=active?t[9]:20,x=active?t[7]:20,y=active?t[8]:22
 box.hidden=!!active&&(!w||t[4]===8||t[4]===9)
 box.className=active?(t[26]?'':'scan'):'learn'
 Object.assign(box.style,{left:x*100/60+'%',top:y*100/80+'%',width:w*100/60+'%',height:2*w*100/80+'%'})
 controls()
}
async function command(c){
 const stop=c==='X',run=['1','2','3'].includes(c)
 if(!stop&&(pending||active||document.hidden||last===null||performance.now()-stamp>800))return
 const id=++opid
 if(run){armed=true;runAt=performance.now()}
 if(stop)armed=false
 pending=true;controls()
 const abort=new AbortController(),timeout=setTimeout(()=>abort.abort(),1300)
 try{
  const r=await fetch('/cmd',{method:'POST',keepalive:true,signal:abort.signal,headers:{'X-Cup':c,'X-Page':String(page),'X-Version':String(version),'X-Frame':String(last||0)}})
  if(id!==opid)return
  if(!r.ok&&run)armed=false
  el('feedback').textContent=r.ok?(stop?'已请求停止，请核对待机状态':'指令已受理，请核对板端状态'):'指令未受理，请检查画面、模板与运行状态'
 }catch(e){if(id===opid){el('feedback').textContent='指令未确认，请检查设备';if(run)command('X')}}
 finally{clearTimeout(timeout);if(id===opid){pending=false;controls()}}
}
modes.forEach(b=>b.onclick=()=>{choice=+b.dataset.mode;controls()})
el('start').onclick=()=>command(String(choice))
el('stop').onclick=()=>command('X')
el('teach').onclick=()=>command('T');el('add').onclick=()=>command('A');el('home').onclick=()=>command('H')
function leave(){if(armed)command('X')}
window.addEventListener('pagehide',leave)
document.addEventListener('visibilitychange',()=>{if(document.hidden)leave()})
setInterval(controls,300)
function show(msg,live=false){
 el('state').textContent=msg;el('state').className=live?'live':''
 el('hint').textContent=live?'':msg
 if(!live){el('box').hidden=true;times=[];el('fps').textContent='0.0';el('rx').textContent='—';el('ms').textContent='—'}
}
function draw(buf){
 const a=new Uint8Array(buf),v=new DataView(buf),w=a[6],h=w===60?80:40
 if(a[7]!==1||!((w===60&&a.length===4838)||(w===30&&a.length===2438)))throw Error()
 const seq=v.getUint32(0,true)
 if(seq===last)return
 if(canvas.width!==w){canvas.width=w;canvas.height=h}
 const im=ctx.createImageData(w,h),d=im.data
 for(let i=0,j=38;i<d.length;i+=4){
  let p=a[j++]
  if(w===60){d[i]=(p>>5)*255/7;d[i+1]=(p>>2&7)*255/7;d[i+2]=(p&3)*85}
  else{p=p*256+a[j++];d[i]=(p>>11)*255/31;d[i+1]=(p>>5&63)*255/63;d[i+2]=(p&31)*255/31}
  d[i+3]=255
 }
 ctx.putImageData(im,0,0);lastProgress=Date.now();last=seq;stamp=performance.now()
 telemetry(a.subarray(8,38));times.push(stamp);times=times.filter(t=>stamp-t<=4000)
 el('fps').textContent=times.length>2?((times.length-1)*1000/(stamp-times[0])).toFixed(1):'—'
 const rate=v.getUint16(4,true)
 el('rx').textContent=rate?(rate/10).toFixed(1):'—'
 el('size').textContent='OV7725 · '+w+' × '+h+' · HTTP'
 show('● 实时',true)
}
let lastProgress=Date.now(),recoveries=0
function recover(){
 if(document.hidden)return
 recoveries++
 show('画面暂停，自动恢复 '+recoveries)
 restart()
}
setInterval(()=>{if(!document.hidden&&Date.now()-lastProgress>3500)recover()},500)
window.addEventListener('focus',()=>{if(Date.now()-lastProgress>1500)recover()})
async function pull(e){
 if(e!==epoch||document.hidden)return
 const ac=job=new AbortController(),start=performance.now(),id=setTimeout(()=>ac.abort(),1800)
 let wait=60
 try{
  const r=await fetch('/frame',{cache:'no-store',signal:ac.signal,headers:{'X-Page':String(page),...(last===null?{}:{'X-Frame':String(last)})}})
  const buf=await r.arrayBuffer()
  if(e!==epoch)return
  version=Number(r.headers.get('X-Version'))||0; if(r.status===503){lastProgress=Date.now();show('等待相机数据');last=null;wait=350}
  else if(r.status===204){if(performance.now()-stamp>1800){show('画面暂停，等待新帧');wait=250}}
  else if(r.ok){draw(buf);el('ms').textContent=Math.round(performance.now()-start);wait=80}
  else throw Error()
  fails=0
 }catch(err){if(e===epoch){show('热点未响应，自动重试');wait=Math.min(2000,200*++fails)}}
 finally{clearTimeout(id);if(e===epoch)timer=setTimeout(()=>pull(e),Math.max(15,wait-(performance.now()-start)))}
}
function restart(){lastProgress=Date.now();epoch++;clearTimeout(timer);if(job)job.abort();times=[];fails=0;pull(epoch)}
document.addEventListener('visibilitychange',restart);window.addEventListener('online',restart)
window.addEventListener('pageshow',e=>{if(e.persisted)restart()});el('retry').onclick=restart;restart()
</script></html>)HTML";
