import server as s
import sys,time,glob
from PIL import ImageFilter
s.PORT=sys.argv[1] if len(sys.argv)>1 else next(iter(glob.glob('/dev/cu.usbserial-*')), '/dev/cu.usbserial-120')
baud=int(sys.argv[2]) if len(sys.argv)>2 else 115200
assert baud in (115200,921600)
if baud==115200:s.open_serial=s.ct.open_serial
s.HERE=s.HERE/'preview'
s.CENTER._send=lambda *args:None
s.Handler.do_POST=lambda self:self.send_error(405)
lut=bytes(i^48 if ((i>>4)^(i>>5))&1 else i for i in range(256))
def decode(data,w,h):
    return s.ct.decode_rgb565(data.translate(lut)) if (w,h)==(320,240) else original(data.translate(lut),w,h)
original=s.decode_rgb565_size
s.decode_rgb565_size=decode
class Preview(s.Center):
    last=0
    def _handle_frame(self,payload,img=None):
        if img is None:img=decode(payload,320,240)
        png=s.png_data_url(img.filter(ImageFilter.MedianFilter(3)))
        now=time.monotonic()
        with self.lock:
            self.frames+=1
            self.frame_png=png
            self.decision=f'{img.width} × {img.height}  ·  {baud} baud'
            if self.last:self.decision+=f'  ·  {now-self.last:.2f} 秒/帧'
            self.last=now
            self.progress=100
            self.progress_text=f'已接收第 {self.frames} 帧'
    def _send(self,*args):pass
s.CENTER=Preview()
if __name__=='__main__':s.main()
