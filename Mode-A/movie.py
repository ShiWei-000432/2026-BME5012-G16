from PIL import Image,ImageDraw,ImageFont
import pathlib,sys,subprocess,bisect
root=pathlib.Path(sys.argv[1]);data=[]
for line in (root/'data').read_text().splitlines():
 t,n,*a=line.split();data.append((float(t),n,list(map(int,a))))
t0=next(t for t,n,a in data if a[3]>0)-2
t1=min(data[-1][0],max(t for t,n,a in data if a[1])+4);ts=[r[0] for r in data];fps=10
ff=subprocess.Popen(['ffmpeg','-loglevel','error','-n','-f','rawvideo','-pix_fmt','rgb24','-s','960x540','-r',str(fps),'-i','-','-c:v','libx264','-crf','20','-pix_fmt','yuv420p','-movflags','+faststart',sys.argv[2]],stdin=subprocess.PIPE)
base='/System/Library/Fonts/Supplemental/Arial'
fonts={i:ImageFont.truetype(base+' Unicode.ttf',i) for i in (16,19,23,30,36)}
mint='#66e8ca';grey='#a6bdd0'
labels=['待机','已学习','候选','超时','纹理不足','模板已满','正在居中','居中确认','暂时丢失','重新搜索','到达限位']
prior=None
for j in range(int((t1-t0)*fps)+1):
 t=t0+j/fps;k=max(0,bisect.bisect_right(ts,t)-1)
 _,n,a=data[k]
 if prior!=n:
  im=Image.new('RGB',(960,540),'#0a1828');im.paste(Image.open(root/(n+'.png')),(30,30))
  d=ImageDraw.Draw(im)
  def txt(x,y,s,size=19,c='#ffffff'):d.text((x,y),s,font=fonts[size],fill=c)
  txt(425,28,'BME5012    /    G16                                    MODE A',19,mint)
  txt(425,68,'人工视觉主动搜索',36)
  txt(425,128,'STM32H750   V4.6.3     +     OV7725',19,grey)
  txt(425,181,('搜索中' if a[1] and not a[4] else labels[a[4]]),30,mint)
  txt(425,240,'匹配得分    %d     /    100'%a[5],23)
  txt(425,283,'角度指令    %d°   →   %d°'%(a[24],a[25]),23)
  txt(425,334,'本轮访问次数     70°  —  110°',16,grey)
  for i,v in enumerate(a[15:24]):
   x=425+i*54;d.rectangle((x,368,x+44,405),fill='#216660' if a[0]==i else '#1d344b');txt(x+14,372,str(v))
  txt(425,424,'USB 实时采集   /   原速播放   /   无插帧',16,grey)
  txt(425,473,'T + %05.1f s         FRAME  %s'%(ts[k]-t0,n),19,mint)
  prior=n;buf=im.tobytes()
 ff.stdin.write(buf)
ff.stdin.close();assert ff.wait()==0
