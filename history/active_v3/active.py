#!/usr/bin/env python3
"""OV7725 live preview on this computer. Serial 115200, OVF2 frames."""
import io
import os
import struct
import termios
import threading
import time
import zlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

import fcntl
from PIL import Image

import glob
BAUD = 115200
HTTP_PORT = 8765

state = {
    "png": b"",
    "frames": 0,
    "fps": 0.0,
    "status": "等待画面",
    "diag": "",
    "updated": 0.0,
}
lock = threading.Lock()


def open_serial():
    ports = glob.glob("/dev/cu.usbserial-*")
    if len(ports) != 1:
        raise OSError("需要唯一的 USB 串口")
    fd = os.open(ports[0], os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    attrs = termios.tcgetattr(fd)
    attrs[0] = 0
    attrs[1] = 0
    attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
    attrs[3] = 0
    attrs[4] = termios.B115200
    attrs[5] = termios.B115200
    termios.tcsetattr(fd, termios.TCSANOW, attrs)
    fcntl.ioctl(fd, 0x80045402, struct.pack("I", BAUD))
    return fd


D45 = bytes((v & 207) | ((v & 16)<<1) | ((v & 32)>>1) for v in range(256))
def rgb565_image(raw, w, h):
    raw = raw.translate(D45)
    img = Image.new("RGB", (w, h))
    px = img.load()
    for y in range(h):
        row = y * w
        for x in range(w):
            i = (row + x) * 2
            b0 = raw[i]
            b1 = raw[i + 1]
            r = (b0 >> 3) & 0x1F
            g = ((b0 & 0x07) << 3) | (b1 >> 5)
            b = b1 & 0x1F
            px[x, y] = ((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2))
    return img.transpose(Image.Transpose.ROTATE_270).resize((360, 480), Image.NEAREST) if w < 320 else img.transpose(Image.Transpose.ROTATE_270)


def decode_payload(payload, w, h):
    method = payload[0]
    body = payload[1:]
    expected = w * h * 2
    if method == 0:
        raw = body
    elif method == 2:
        raw = zlib.decompress(body)
    else:
        raise ValueError(f"method {method}")
    if len(raw) != expected:
        raise ValueError("length")
    return rgb565_image(raw, w, h)


def reader():
    global port_fd
    times = []
    while True:
        fd = None
        try:
            fd = open_serial()
            port_fd=fd
            buf = bytearray()
            with lock:
                state["status"] = "串口已打开"
            while True:
                try:
                    chunk = os.read(fd, 8192)
                except BlockingIOError:
                    time.sleep(0.005)
                    continue
                if not chunk:
                    time.sleep(0.01)
                    continue
                buf.extend(chunk)
                while True:
                    idx = buf.find(b"OVF2")
                    if idx < 0:
                        if len(buf) > 200000:
                            del buf[:-16]
                        break
                    if len(buf) < idx + 12:
                        break
                    w, h, plen = struct.unpack_from("<HHI", buf, idx + 4)
                    if not (0 < plen < 200000 and 0 < w <= 320 and 0 < h <= 240):
                        del buf[: idx + 4]
                        continue
                    if len(buf) < idx + 12 + plen:
                        break
                    payload = bytes(buf[idx + 12 : idx + 12 + plen])
                    head = bytes(buf[max(0, idx - 400) : idx])
                    del buf[: idx + 12 + plen]
                    try:
                        img = decode_payload(payload, w, h)
                    except Exception as exc:
                        with lock:
                            state["status"] = f"解帧失败 {exc}"
                        continue
                    out = io.BytesIO()
                    img.save(out, format="PNG")
                    now = time.time()
                    times.append(now)
                    times[:] = [t for t in times if now - t <= 3]
                    fps = (len(times) - 1) / (times[-1] - times[0]) if len(times) > 1 and times[-1] > times[0] else 0
                    if head[-34:-30]!=b"ASV3": continue
                    data=list(head[-30:])
                    if data[0]>8 or data[1]>3 or data[6]>8 or data[4]>10: continue
                    if data[1] or (data[4] in (2,3) and state.get("active")!=data):
                        log=Path(__file__).with_name("search.csv")
                        try:
                            with log.open("a") as fp:
                                if fp.tell()==0: fp.write("time,angle_command,mode,step,ready,result,score,next_command,x,y,width,ncc,color,edge,best,best_angle,n70,n75,n80,n85,n90,n95,n100,n105,n110,tracking,misses,round,center_count\n")
                                row=[data[24],*data[1:6],data[25],*data[7:14],70+5*data[14],*data[15:24],*data[26:]]
                                fp.write(time.strftime("%Y-%m-%d %H:%M:%S")+","+ ",".join(map(str,row))+"\n")
                        except OSError: pass
                    with lock:
                        state["active"]=data
                        state["png"]=out.getvalue()
                        state["frames"]+=1
                        state["fps"]=fps
                        state["status"]="在线"
                        state["updated"]=now
        except Exception as exc:
            with lock:
                state["status"] = f"串口重连：{exc}"
            time.sleep(0.6)
        finally:
            port_fd=None
            if fd is not None:
                try:
                    os.close(fd)
                except OSError:
                    pass


from pathlib import Path
PAGE = Path(__file__).with_name("index.html").read_text()
port_fd=None

class H(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
        return

    photo_lock = threading.Lock()
    def do_POST(self):
        if self.path in ['/cmd/'+c for c in '123XHTA'] and self.headers.get('X-Camera')=='snapshot':
            if port_fd is None or time.time()-state['updated']>4:
                return self.send_error(503)
            os.write(port_fd,self.path[-1].encode())
            self.send_response(204)
            self.end_headers()
            return
        import subprocess, tempfile
        from pathlib import Path
        if self.path != '/photo' or self.headers.get('X-Camera') != 'snapshot':
            return self.send_error(403)
        with self.photo_lock, tempfile.TemporaryDirectory(dir='/tmp') as folder:
            path = Path(folder)/'image.raw'
            try:
                cmd = 'adapter speed 1000; gdb_port disabled; tcl_port disabled; telnet_port disabled; init; if {[mrw 0x400204c4] != 0x24000000} {error "unexpected DMA buffer"}; dump_image %s 0x24000000 153600; shutdown' % path
                subprocess.run(['/opt/homebrew/bin/openocd','-f','interface/stlink.cfg','-f','target/stm32h7x.cfg','-c',cmd],check=True,timeout=10,capture_output=True)
                raw=path.read_bytes()
                if len(raw)!=153600: raise ValueError()
                out=io.BytesIO()
                rgb565_image(raw,320,240).save(out,format='PNG')
            except Exception:
                return self.send_error(503)
        self.send_response(200)
        self.send_header('Content-Type','image/png')
        self.send_header('Cache-Control','no-store')
        self.end_headers()
        self.wfile.write(out.getvalue())

    def do_GET(self):
        if self.path.startswith("/frame.png"):
            with lock:
                data = state["png"]
            self.send_response(200)
            self.send_header("Content-Type", "image/png")
            self.send_header("Cache-Control", "no-store")
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)
            return
        if self.path.startswith("/api/state"):
            import json
            with lock:
                body = json.dumps({
                    "frames": state["frames"],
                    "fps": state["fps"],
                    "status": "超过 4 秒无新图像" if state["updated"] and time.time()-state["updated"]>4 and not state["status"].startswith("串口") else state["status"],
                    "active":state.get("active"),
                }, ensure_ascii=False).encode()
            self.send_response(200)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        data = PAGE.encode()
        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)


if __name__ == "__main__":
    threading.Thread(target=reader, daemon=True).start()
    srv = ThreadingHTTPServer(("127.0.0.1", HTTP_PORT), H)
    print(f"preview http://127.0.0.1:{HTTP_PORT}", flush=True)
    srv.serve_forever()
