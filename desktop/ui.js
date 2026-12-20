
const el=id=>document.getElementById(id),buttons=[...document.querySelectorAll('[data-c]')];
async function post(path){let r=await fetch(path,{method:'POST',headers:{'X-Camera':'snapshot'}});if(!r.ok)throw Error();return r}
buttons.forEach(b=>b.onclick=async()=>{try{await post('/cmd/'+b.dataset.c);el('msg').textContent='已发送，等待开发板更新'}catch{el('msg').textContent='发送失败，请检查连接'}})
el('snap').onclick=async function(){this.disabled=true;try{let p=el('photo');let r=await post('/photo');if(p.src)URL.revokeObjectURL(p.src);p.src=URL.createObjectURL(await r.blob())}catch{el('msg').textContent='原图读取失败，请检查 ST-Link'}finally{this.disabled=false}}
let last=-1;
async function tick(){try{
let s=await(await fetch('/api/state')).json(),a=s.active;
if(!a||s.status!=='在线')throw Error();
let [i,m,n,t,r,q,j,x,y,w,ncc,color,edge,best,where,...tail]=a; const counts=tail.slice(0,9),[angle,next,tracking,miss,round,hold]=a.slice(24);
buttons.forEach(b=>b.disabled=/[123]/.test(b.dataset.c)&&(!t||!!m));
if(last!==s.frames){last=s.frames;el('v').src='/frame.png?f='+last;el('msg').textContent=''}
el('status').textContent=m?['','随机搜索','固定扫描','记忆搜索'][m]+'中':[t?'已就绪':'等待示范','已记住目标','模板匹配达标，保持位置','本轮未确认目标','对比度过低，请重新示范','已存满三份样本'][r];
if(m===3)el('status').textContent=({6:'正在居中',7:'居中跟踪',8:'暂时丢失 · '+miss+'/3',9:'重新搜索 · 第 '+(round+1)+' 轮'})[r]||'主动搜索中';
if(r===10)el('status').textContent='已到转动边界';
el('info').textContent='采集时指令 '+(angle)+'°　·　'+s.fps.toFixed(1)+' 帧/秒';
el('detail').textContent=(tracking?'跟踪中':'第 '+n+' / 15 步')+'　·　匹配 '+(t?q:'—')+'　·　指令角度 '+(next)+'°';
el('detail').textContent+=' · 样本 '+t+'/3 · 亮度相关 '+ncc+' · 颜色 '+color+' · 边缘 '+edge+' · 本轮最高 '+best+' 分（'+(70+5*where)+'°）';
const box=el('box');box.hidden=!t||q<45||!w;
Object.assign(box.style,{left:x/60*100+'%',top:y/80*100+'%',width:w/60*100+'%',height:2*w/80*100+'%',borderColor:(tracking||r===2)&&r!==8&&q>=56&&ncc>=55&&color>=40?'#308bff':'#ffac30'});
el('grid').innerHTML=counts.map((v,k)=>'<b style="background:'+(k===i?'#98e8cd':'white')+'">'+(70+5*k)+'°<br>'+v+'</b>').join('');
}catch{el('status').textContent='等待开发板数据';buttons.forEach(b=>b.disabled=true)}}
tick();setInterval(tick,350)
