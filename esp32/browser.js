const {chromium}=require('./testlib/node_modules/playwright-core'),{WebSocketServer}=require('./testlib/node_modules/ws')
const http=require('http'),assert=require('node:assert/strict'),fs=require('fs')
const html=fs.readFileSync('radio/page.h','utf8').split('R"HTML(')[1].split(')HTML"')[0]
const commands=[]; let refuse=false,initCount=0
const server=http.createServer((r,res)=>{
 if(r.url==='/health'){res.end('[62,17,0,1,2,1,0,2,1,8,0,90]');return}
 if(r.url==='/open'){assert.equal(r.headers['x-cup'],'3');res.end(Buffer.alloc(16));return}
 if(r.url==='/frame'){const frame=Buffer.alloc(4838);frame.writeUInt32LE(seq);res.end(frame);return}
 if(r.method==='POST'&&r.headers['x-cup']==='3'){commands.push(r.url);res.writeHead(204);res.end();return}
 res.writeHead(200,{'Content-Type':'text/html; charset=utf-8'});res.end(html)
})
let seq=0,acks=0,sessions=0,small=false,paused=false,client,errors=[]
const video=http.createServer();const sockets=new WebSocketServer({server:video,path:'/live'})
sockets.on('connection',s=>{
 sessions++;client=s;s.pending=[]
 s.on('message',b=>{if(!s.ready){assert.equal(b.length,16);s.ready=true;initCount++;return}assert.equal(b.length,4);setTimeout(()=>{assert.equal(b.readUInt32LE(),s.pending.shift());acks++},200)})
})
const timer=setInterval(()=>{
 if(paused)return
 seq++
 for(const s of sockets.clients){
 if(refuse||!s.ready||s.pending.length>=2||s.readyState!==1)continue
 const b=Buffer.alloc(small?2438:4838);b.writeUInt32LE(seq);b.writeUInt16LE(66,4);b.writeUInt16LE(200,6)
 b[8+25]=90;b[8+4]=small?7:0
 if(small){for(let i=38;i<b.length;i+=2)b.writeUInt16BE(0x07e0,i)}else b.fill(224,38)
 s.pending.push(seq);s.send(b)
 }
},151)
let browser
;(async()=>{
 await new Promise(r=>server.listen(0,'127.0.0.1',r))
 await new Promise(r=>video.listen(0,'127.0.0.1',r))
 browser=await chromium.launch({executablePath:'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',headless:true})
 const p=await browser.newPage({viewport:{width:390,height:844},isMobile:true})
 await p.addInitScript(port=>{const Native=WebSocket;window.WebSocket=class extends Native{constructor(url){if(!url.endsWith(':81/live'))throw Error(url);super(url.replace(':81/live',':'+port+'/live'))}}},video.address().port)
 p.on('pageerror',e=>errors.push(e.message))
 await p.goto('http://127.0.0.1:'+server.address().port+'/?v=43')
 await p.waitForFunction(()=>document.querySelector('#state').textContent==='就绪')
 const pixel=()=>p.evaluate(()=>Array.from(document.querySelector('canvas').getContext('2d').getImageData(5,5,1,1).data))
 assert.deepEqual(await pixel(),[255,0,0,255])
 const start=Date.now(),count=acks
 await p.waitForTimeout(8200)
 const fps=(acks-count)*1000/(Date.now()-start)
 console.log('Local Chrome synthetic input 6.62 FPS; ACK FPS',fps.toFixed(2),await p.textContent('#fps'));assert(fps>5.5&&fps<7.5)
 for(let i=0;i<6;i++){await p.locator('button').nth(i).click();await p.waitForFunction(n=>document.querySelector('#msg').textContent.length>0,i)}
 await p.waitForTimeout(150)
 assert.match(await p.textContent('#health'),/有效 62 .*溢出 0 .*线路错误 1 .*坏帧 2/)
 assert.deepEqual(commands,'TAH3XB'.split('').map(c=>'/cmd?c='+c))
 small=true;await p.waitForFunction(()=>document.querySelector('#state').textContent==='居中跟踪')
 assert.deepEqual(await pixel(),[0,255,0,255])
 paused=true;await p.waitForTimeout(1500);assert.match(await p.textContent('#fps'),/WS/)
 assert.deepEqual(await pixel(),[0,255,0,255])
 client.terminate();paused=false;small=false
 await p.waitForFunction(()=>document.querySelector('#state').textContent==='就绪',null,{timeout:5000})
 assert(sessions>=2&&initCount>=2);
 assert.match(await p.textContent('#network'),/设备离开 1 次 · 原因码 8/)
 const before=acks
 await p.context().setOffline(true);client.terminate()
 await p.waitForTimeout(4200)
 await p.context().setOffline(false)
 await p.waitForFunction(()=>document.querySelector('#state').textContent==='就绪',null,{timeout:10000})
 await p.waitForTimeout(1100);assert(acks>before+2)
 console.log('offline and online recovery PASS')
 await p.evaluate(()=>window.dispatchEvent(new PageTransitionEvent('pageshow',{persisted:true})))
 await p.waitForTimeout(1200);assert(acks>before+6)
 refuse=true;await p.reload()
 await p.waitForFunction(()=>document.querySelector('#fps').textContent.includes('HTTP'),null,{timeout:6500})
 assert.equal(await p.textContent('#state'),'就绪')
 console.log('WebSocket silent, HTTP fallback PASS');assert.deepEqual(errors,[])
 console.log('Both pixel formats, six button requests, freeze, reconnect PASS; sessions',sessions)
})().catch(e=>{console.error(e);process.exitCode=1}).finally(async()=>{clearInterval(timer);if(browser)await browser.close();sockets.close();video.close();server.close()})
