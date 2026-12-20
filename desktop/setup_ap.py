#!/usr/bin/env python3
import os,tty,glob,time,getpass,re,struct,termios
def setup():
 ports=glob.glob('/dev/cu.usbmodem*')
 if len(ports)!=1: raise SystemExit('请仅连接一块 XIAO USB 串口设备')
 fd=os.open(ports[0],os.O_RDWR|os.O_NOCTTY)
 old=termios.tcgetattr(fd)
 try:
  tty.setraw(fd)
  import select
  def status():
   data=b''
   end=time.monotonic()+9
   while time.monotonic()<end:
    if select.select([fd],[],[],1)[0]:
     part=os.read(fd,1024)
     if not part: break
     data+=part
     while b'\n' in data:
      line,data=data.split(b'\n',1)
      if line.strip() in (b'CUP4 READY',b'CUP4 CONFIGURED',b'CUP4 AP',b'CUP4 FAIL',b'CUP4 VOLATILE'):return line.strip()
   raise SystemExit('未收到 V4 应答')
  state=status()
  if state==b'CUP4 CONFIGURED':return print('热点已配置')
  if state!=b'CUP4 READY':raise SystemExit('设备未就绪')
  p=getpass.getpass('设置 CupTrack-V4 热点密码，12～63 位字母数字，输入不显示：')
  if not re.fullmatch('[A-Za-z0-9]{12,63}',p) or p!=getpass.getpass('再次输入确认：'):raise SystemExit('格式或确认不符，未发送')
  pkt=b'CUP3P'+struct.pack('<H',len(p))+p.encode()
  termios.tcflush(fd,termios.TCIFLUSH)
  if os.write(fd,pkt)!=len(pkt):raise SystemExit('串口发送不完整')
  result=status()
  while result==b'CUP4 READY':result=status()
  if result!=b'CUP4 AP':raise SystemExit('热点启动或保存未确认')
  print('请连接 CupTrack-V4，打开 http://192.168.4.1/')
 finally:
  termios.tcsetattr(fd,termios.TCSANOW,old)
  os.close(fd)
if __name__=='__main__':setup()
