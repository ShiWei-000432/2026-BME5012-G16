#pragma once
const char PAGE[] PROGMEM=R"HTML(<!doctype html><html lang="zh"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>水杯跟踪</title>
<style>body{background:#102b30;color:#e9fbf8;font:16px system-ui;margin:20px auto;max-width:520px;text-align:center}canvas{width:min(65vw,285px);border-radius:14px;background:#193c42}button{font:inherit;padding:12px;border-radius:10px;border:0;margin:4px;background:#a3f1ce;color:#142c2a}small{color:#b9ced0}#stop{background:#ffbb96}</style>
<small>XIAO ESP32S3　/　OV7725 · V4.2</small><h2 id="state">连接中</h2><canvas width="360" height="480"></canvas><p id="info"></p>
<button onclick="cmd('T')">记住杯子</button><button onclick="cmd('A')">追加</button><button onclick="cmd('H')">回中</button><br>
<button onclick="cmd('3')">搜索并跟踪</button><button id="stop" onclick="cmd('X')">停止</button><p><button onclick="cmd('B')">允许 BLE 控制 60 秒</button></p><p id="msg"></p>
<script>
const $=id=>document.getElementById(id),g=document.querySelector('canvas').getContext('2d');
async function cmd(c){
 try{let res=await fetch('/cmd?c='+c,{method:'POST',headers:{'X-Cup':'3'}});$('msg').textContent=res.ok?(c==='B'?'已开放附近 BLE 控制 60 秒':'已发送，请等待新画面'):res.status===503?'相机暂时离线':'指令失败 '+res.status}catch{$('msg').textContent='发送失败'}}
let seq=-1,frames=0,since=Date.now(),rate="…";
async function render(){
 try{
 let r=await fetch('/data?prev='+seq,{cache:'no-store'});
 if(r.status===204){setTimeout(render,45);return;}
 if(!r.ok)throw Error(r.status===503?'未收到 STM32 图像':'HTTP '+r.status);
 let b=await r.arrayBuffer();if(![9630,2430].includes(b.byteLength))throw Error("帧长度异常 "+b.byteLength);let a=new Uint8Array(b,0,30);
 g.imageSmoothingEnabled=false;
if(b.byteLength===9630||b.byteLength===2430){
 let w=b.byteLength===9630?60:30,h=w*4/3,raw=new Uint8Array(b,30);
 let t=document.createElement('canvas');t.width=w;t.height=h;
 let ctx=t.getContext('2d'),pixels=ctx.createImageData(w,h);
 for(let i=0;i<w*h;i++){
 let p=(raw[2*i]<<8)|raw[2*i+1],d=4*i;
 pixels.data[d]=(p>>11)*255/31;pixels.data[d+1]=((p>>5)&63)*255/63;pixels.data[d+2]=(p&31)*255/31;pixels.data[d+3]=255;
 }
 ctx.putImageData(pixels,0,0);g.drawImage(t,0,0,360,480);
}else{
 let img=await createImageBitmap(new Blob([b.slice(30)],{type:'image/png'}));
 g.imageSmoothingEnabled=false;g.drawImage(img,0,0,360,480);img.close();}
 g.lineWidth=2;g.strokeStyle='#69ffce';g.strokeRect(120,132,120,240);
 if(a[3]&&a[5]>=45){g.strokeStyle=a[26]&&a[4]!=8?'#35caff':'#ffa842';g.strokeRect(a[7]*6,a[8]*6,a[9]*6,a[9]*12)}
 $('state').textContent=['就绪','已记住','已确认','未找到','对比度不足','模板已满','调整中','居中跟踪','暂时丢失','重新搜索','到达边界'][a[4]]||'搜索中';
 if(a[1]&&a[4]==0)$('state').textContent='搜索中';
 seq=r.headers.get('X-Frame')||-1;
 frames++;let elapsed=Date.now()-since;
 if(elapsed>=2000){rate=(frames*1000/elapsed).toFixed(1);frames=0;since=Date.now();}
 $('info').textContent=rate+' 帧/秒 · 指令 '+a[25]+'° · 匹配 '+a[5]+' · 模板 '+a[3]+'/3';
 }catch(e){$('state').textContent='画面暂停 · '+e.message}
 setTimeout(render,40)}
render()
</script></html>)HTML";
