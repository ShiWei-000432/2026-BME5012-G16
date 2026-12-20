"""Render the Mode A wiring, software and measured trace as standalone SVG."""
import csv
from pathlib import Path
from html import escape
folder=Path(__file__).resolve().parent
out=folder/'figures'
navy='#112F41';teal='#00796F';blue='#2459AA';amber='#A84A11';gray='#456072';grid='#D4E1E6'
def rect(x,y,w,h,fill='white',stroke='none',r=12):
 s.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{fill}" stroke="{stroke}" stroke-width="2"/>')
def txt(x,y,label,size=22,color=navy,align='start',bold=500):
 s.append(f'<text x="{x}" y="{y}" font-size="{size}" text-anchor="{align}" font-weight="{bold}" fill="{color}">{escape(str(label))}</text>')
def line(d,c=gray,ends='',dash='',width=3):
 mark=''.join(f' marker-{e}="url(#a{c[1:]})"' for e in ['start','end'] if e in ends)
 s.append(f'<path d="{d}" stroke="{c}" stroke-width="{width}" fill="none" stroke-linejoin="round" stroke-dasharray="{dash or "none"}"{mark}/>')
def init(i,title,desc,h):
 global s
 s=[f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1200 {h}" width="1200" height="{h}" font-family="Arial, PingFang SC, Microsoft YaHei, Noto Sans CJK SC, sans-serif"><title>{title}</title><desc>{desc}</desc>']
 for c in [teal,blue,amber,gray]:
  s.append(f'<marker id="a{c[1:]}" orient="auto-start-reverse" markerWidth="8" markerHeight="8" refX="7" refY="4"><path d="M0 0 L8 4 L0 8Z" fill="{c}"/></marker>')
 rect(0,0,1200,h,'#F4F8FA',r=0);rect(0,0,1200,92,navy,r=0)
 txt(35,57,title,33,'white',bold=700);txt(1165,55,'BME5012   /   G16      +      0'+str(i),20,'#88E8D2','end',700)
def save(name):
 (out/(name+'.svg')).write_text('\n'.join(s+['</svg>']))
def panel(x,y,w,h,title):
 rect(x,y,w,h,'white',grid)
 txt(x+20,y+38,title,24,navy,bold=700)
 line(f'M{x+1} {y+57}h{w-2}',grid,width=2)
def pin(a,b,y,left,right,c,ends):
 txt(a-13,y+7,left,21,c,'end',600);txt(b+13,y+7,right,21,c,'start',600)
 line(f'M{a} {y}H{b}',c,ends)
init(1,'模块接线原理图','两板独立 USB 供电，串口交叉连接。只标注本机已确认的接口。',735)
panel(30,196,238,229,'OV7725');panel(411,196,354,397,'STM32H750');panel(906,196,264,288,'XIAO ESP32-S3');panel(30,456,238,137,'SG90')
for x,label in [(585,'USB 供电 · 主控'),(1035,'USB-C 供电 · 无线板')]:
 txt(x,139,label,22,amber,'middle',600);line(f'M{x} 153V194',amber,'end')
pin(268,411,291,'SIOC','PB8',blue,'start')
pin(268,411,337,'SIOD','PB9',blue,'startend')
pin(268,411,386,'像素与时序','DCMI ¹',teal,'end')
pin(268,411,551,'信号线','PA0 / TIM2',blue,'start')
pin(765,906,291,'PD8 · TX','D4 / GPIO5 · RX',teal,'end')
pin(765,906,337,'PD9 · RX','D5 / GPIO6 · TX',blue,'start')
pin(765,906,386,'GND','GND',gray,'')
txt(1038,450,'UART   1 Mbps',20,gray,'middle')
line('M836 386v28m-16 0h32m-26 7h20m-15 7h10',gray,width=2)
txt(427,452,'USART3 连接无线板',20,gray)
txt(427,488,'TIM2 输出舵机控制脉冲',20,gray)
for y,c,l in [(525,teal,'图像 / 状态'),(570,blue,'控制 / 配置')]:
 line(f'M912 {y}h50',c,'end');txt(986,y+7,l,21,c)
txt(32,641,'¹ 摄像头 D0–D7、同步与时钟沿用原底板，未逐针核验。图中省略模块供电细节。',21,gray)
txt(32,684,'两板各用 USB 供电，保留共地，不跨接 5V 与 VUSB。舵机电源须满足负载要求并与主控共地。',21,amber)
save('wiring')
init(2,'软件架构与控制闭环','手机请求经 XIAO 传给 STM32，STM32 完成识别、搜索和角度控制。',700)
def card(x,y,w,title,body,color=navy):
 rect(x,y,w,110,'white',grid);txt(x+w/2,y+44,title,25,color,'middle',700);txt(x+w/2,y+81,body,20,gray,'middle')
card(38,128,288,'手机浏览器','预览画面 · 选择策略')
card(465,128,286,'XIAO  V4.6.2','热点 · 网页 · 连接监测')
card(884,128,278,'STM32 串口','收指令 · 发预览')
for a,b,label in [(326,465,'HTTP'),(751,884,'UART')]:
 line(f'M{a} 168H{b}',blue,'end');line(f'M{b} 198H{a}',teal,'end');txt((a+b)/2,151,label,18,gray,'middle',700)
rect(24,302,1152,273,'#E1EFF0')
txt(48,347,'STM32H750   /   V4.6.3     板端处理',24,navy,bold=700)
line('M995 238V281H747V380',blue,'end');txt(814,310,'操作指令',19,blue)
line('M490 380V261H940V238',teal,'end');txt(600,288,'图像与状态',19,teal,'middle')
for x,title,body in [(44,'相机采集','OV7725 · RGB565'),(330,'图像校正','检查彩条 · 缩小图像'),(616,'识别与决策','比对样本 · 选择方向'),(902,'控制舵机','水平调整 · 70°–110°')]:
 card(x,380,254,title,body)
for x in [298,584,870]:line(f'M{x} 435h32',teal,'end')
line('M1029 490V536H171V490',blue,'end')
rect(417,516,366,38,'#E1EFF0');txt(600,543,'镜头转向后，再采一帧验证',22,blue,'middle',600)
txt(38,624,'蓝色箭头表示控制方向，绿色箭头表示图像和处理结果的流向。',21,gray)
txt(38,660,'Mac 在结项测试中通过 USB 发命令并记录数据。日常使用由手机操作，识别在 STM32 上完成。',21,gray)
save('architecture')
f=folder.parent/'Mode-A/telemetry.csv'
if not f.exists():f=folder.parent/'v463/final/telemetry.csv'
rows=[r for r in csv.DictReader(f.open()) if 10875<=int(r['frame'])<=10961]
init(3,'跟踪实验  /  角度指令随时间的变化','角度指令从 90° 增加到 102°，随后失锁并重新扫描。',562)
X=lambda t:104+25.6*(t-5)
Y=lambda a:388-(a-70)*5.4
for t,end,c in [(20.045,26.44,'#D4F0E8'),(27.9,44.73,'#FBE8DB')]:rect(X(t),145,X(end)-X(t),263,c,r=0)
for a in [70,80,90,100,110]:
 line(f'M104 {Y(a)}H1128',grid,width=1.6);txt(85,Y(a)+7,str(a)+'°',20,gray,'end')
for t in range(5,46,5):txt(X(t),443,t,20,gray,'middle')
for t,k,c in [(11,'起始居中',gray),(23.2,'102° 居中',teal),(36,'失锁后重新扫描',amber)]:txt(X(t),133,k,22,c,'middle',700)
d=''
for row in rows:
 x=X(float(row['seconds']));y=Y(float(row['goal_deg']))
 d+=f'H{x:.2f}V{y:.2f}' if d else f'M{x:.2f} {y:.2f}'
line(d,navy,width=3.5)
txt(612,481,'学习后的时间（秒）',21,navy,'middle')
txt(35,533,'来源   telemetry.csv   /   第 10875–10961 帧     ·     曲线显示程序发出的目标角度，舵机没有回传实际角度。',20,gray)
save('tracking')
