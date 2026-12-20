#!/usr/bin/env python3
"""电脑端视觉闭环控制中心。"""
from __future__ import annotations

import base64
import io
import json
import os
import sys
import fcntl
import zlib
import struct
import termios
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

import numpy as np
from PIL import Image, ImageOps

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / "biv"))

import cup_track as ct
from vision_simulator import VisionConfig, degrade_patch

IMG_W, IMG_H, IMG_BYTES = 320, 240, 153600
PORT = "/dev/cu.usbserial-1140"
HOST, HTTP_PORT = "127.0.0.1", 8765


def png_data_url(img: Image.Image) -> str:
    buf = io.BytesIO()
    img.save(buf, format="PNG")
    return "data:image/png;base64," + base64.b64encode(buf.getvalue()).decode("ascii")


def open_serial(port: str) -> int:
    fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    attrs = termios.tcgetattr(fd)
    attrs[0] = 0
    attrs[1] = 0
    attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
    attrs[3] = 0
    attrs[4] = termios.B230400
    attrs[5] = termios.B230400
    termios.tcsetattr(fd, termios.TCSANOW, attrs)
    # macOS 的 termios 常量最高只到 230400，921600 要用 IOSSIOSPEED
    fcntl.ioctl(fd, 0x80045402, struct.pack("I", 921600))
    return fd



OUT_W, OUT_H = 80, 60
OUT_BYTES = OUT_W * OUT_H * 2


def unpack_packbits(src: bytes, expected: int) -> bytes:
    out = bytearray()
    i = 0
    while i < len(src) and len(out) < expected:
        h = src[i]
        i += 1
        if h <= 127:
            cnt = h + 1
            chunk = src[i:i + cnt]
            if len(chunk) != cnt:
                raise ValueError("压缩数据不完整")
            out.extend(chunk)
            i += cnt
        elif h >= 129:
            cnt = 257 - h
            if i >= len(src):
                raise ValueError("压缩数据不完整")
            out.extend([src[i]] * cnt)
            i += 1
    if len(out) != expected:
        raise ValueError(f"解压后长度 {len(out)}，不是 {expected}")
    return bytes(out)


def decode_rgb565_size(payload: bytes, w: int, h: int) -> Image.Image:
    a = np.frombuffer(payload, dtype=np.uint8).reshape(h, w, 2).astype(np.uint16)
    b0, b1 = a[:, :, 0], a[:, :, 1]
    r = (b0 >> 3) & 0x1F
    g = ((b0 & 0x07) << 3) | (b1 >> 5)
    b = b1 & 0x1F
    rgb = np.dstack([
        (r << 3) | (r >> 2),
        (g << 2) | (g >> 4),
        (b << 3) | (b >> 2),
    ]).astype(np.uint8)
    return Image.fromarray(rgb, "RGB")


def decode_ovf2(payload: bytes, w: int, h: int) -> Image.Image:
    if not payload:
        raise ValueError("空图像")
    method = payload[0]
    body = payload[1:]
    expected = w * h * 2
    if method == 0:
        raw = body
    elif method == 1:
        raw = unpack_packbits(body, expected)
    elif method == 2:
        raw = zlib.decompress(body)
        if len(raw) != expected:
            raise ValueError("zlib 解压长度不符")
    else:
        raise ValueError(f"未知压缩方式 {method}")
    if len(raw) != expected:
        raise ValueError(f"图像长度 {len(raw)}，不是 {expected}")
    return decode_rgb565_size(raw, w, h)


class Center:
    def __init__(self) -> None:
        self.lock = threading.Lock()
        self.connected = False
        self.error = ""
        self.auto = False
        self.frames = 0
        self.frame_png = ""
        self.obs: dict[str, str] = {}
        self.scores: dict[str, dict] = {}
        self.decision = ""
        self.reported_angle = None
        self.sent_angle = None
        self.pulse = None
        self.ack = "尚未下发"
        self.progress = 0
        self.progress_text = "等待图像"
        self.log: list[dict] = []
        self.pending = None
        self.angle = 90
        self.search_i = 0
        self.flip = False
        self.fd = None
        self.rng = np.random.default_rng(17)
        self.manual_queue: list[int] = []

    def add_log(self, kind: str, text: str) -> None:
        item = {"kind": kind, "time": time.strftime("%H:%M:%S"), "text": text}
        self.log.append(item)
        self.log = self.log[-200:]

    def snapshot(self) -> dict:
        with self.lock:
            return {
                "connected": self.connected,
                "error": self.error,
                "auto": self.auto,
                "frames": self.frames,
                "frame_png": self.frame_png,
                "obs": self.obs,
                "scores": self.scores,
                "decision": self.decision,
                "reported_angle": self.reported_angle,
                "sent_angle": self.sent_angle,
                "pulse": self.pulse,
                "ack": self.ack,
                "progress": self.progress,
                "progress_text": self.progress_text,
                "log": list(self.log),
            }

    def request_angle(self, angle: int, source: str) -> None:
        angle = max(0, min(180, int(angle)))
        with self.lock:
            self.manual_queue.append(angle)
            self.add_log("down", f"{source}，准备发送 {angle}°")

    def set_auto(self, enabled: bool) -> None:
        with self.lock:
            self.auto = bool(enabled)
            self.add_log("dec", "闭环已开始" if self.auto else "闭环已暂停")

    def _send(self, angle: int, why: str) -> None:
        if self.fd is None:
            return
        os.write(self.fd, f"{angle}\r\n".encode())
        with self.lock:
            self.sent_angle = angle
            self.angle = angle
            self.pending = angle
            self.ack = "等待板子回报"
            self.add_log("down", f"已发送 {angle}°，{why}")

    def _handle_text(self, text: str) -> None:
        for raw in text.replace("\r", "\n").split("\n"):
            line = raw.strip()
            if not line:
                continue
            interesting = line.startswith(("SERVO", "DIAG", "DATA", "LIVE", "===", "ID "))
            if not interesting:
                continue
            with self.lock:
                if line.startswith("SERVO"):
                    self.add_log("ack", line)
                    if "angle=" in line:
                        try:
                            part = line.split("angle=", 1)[1]
                            num = ""
                            for ch in part:
                                if ch.isdigit():
                                    num += ch
                                else:
                                    break
                            if num:
                                self.reported_angle = int(num)
                        except Exception:
                            pass
                    if "pulse_us=" in line:
                        try:
                            part = line.split("pulse_us=", 1)[1]
                            num = ""
                            for ch in part:
                                if ch.isdigit():
                                    num += ch
                                else:
                                    break
                            if num:
                                self.pulse = int(num)
                        except Exception:
                            pass
                    if self.pending is not None and self.reported_angle == self.pending:
                        self.ack = f"已确认 {self.pending}°"
                        self.add_log("ack", f"闭环回报一致，角度 {self.pending}°")
                        self.pending = None
                else:
                    self.add_log("up", line[:180])

    def _region_obs(self, img: Image.Image):
        vc = VisionConfig()
        w, h = img.size
        boxes = {
            "left": (0, 0, w // 3, h),
            "center": (w // 3, 0, 2 * w // 3, h),
            "right": (2 * w // 3, 0, w, h),
        }
        scores = {}
        obs_urls = {}
        for name, box in boxes.items():
            patch = ImageOps.pad(img.crop(box), (60, 60), method=Image.Resampling.LANCZOS, color=(235, 235, 235))
            obs = degrade_patch(patch, vc, self.rng)
            score = float(ct.recognize_target(obs, target="cup", vision_config=vc))
            label = ct.classify_target(score, target="cup")
            scores[name] = (score, label)
            small = Image.fromarray(obs, "RGB").resize((128, 128), Image.Resampling.NEAREST)
            obs_urls[name] = png_data_url(small)
        return scores, obs_urls

    def _handle_frame(self, payload: bytes, img: Image.Image | None = None) -> None:
        if img is None:
            img = ct.decode_rgb565(payload)
        scores, obs_urls = self._region_obs(img)
        with self.lock:
            angle = self.angle
            search_i = self.search_i
            flip = self.flip
            auto = self.auto
        nxt, search_i, where, reason = ct.decide(scores, angle, search_i, flip)
        preview = img.resize((640, 480), Image.Resampling.NEAREST)
        with self.lock:
            self.frames += 1
            self.frame_png = png_data_url(preview)
            self.obs = obs_urls
            self.scores = {
                k: {"score": scores[k][0], "label": scores[k][1]} for k in ("left", "center", "right")
            }
            self.search_i = search_i
            self.decision = reason
            self.progress = 100
            self.progress_text = f"已收到第 {self.frames} 帧，{len(payload)} 字节"
            bits = " ".join(f"{k} {scores[k][0]:.3f}/{scores[k][1]}" for k in ("left", "center", "right"))
            self.add_log("up", f"收到第 {self.frames} 帧。{bits}。{reason}")
        if auto:
            self._send(nxt, reason)

    def run(self) -> None:
        buf = bytearray()
        text = bytearray()
        while True:
            if self.fd is None:
                try:
                    self.fd = open_serial(PORT)
                    with self.lock:
                        self.connected = True
                        self.error = ""
                        self.add_log("up", f"已打开 {PORT}")
                except OSError as exc:
                    with self.lock:
                        self.connected = False
                        self.error = "打不开串口"
                        self.progress_text = str(exc)
                    time.sleep(1)
                    continue
            # manual commands
            cmd = None
            with self.lock:
                if self.manual_queue:
                    cmd = self.manual_queue.pop(0)
            if cmd is not None:
                self._send(cmd, "手动指令")
            try:
                chunk = os.read(self.fd, 16384)
            except BlockingIOError:
                chunk = b""
            except OSError:
                with self.lock:
                    self.connected = False
                    self.error = "串口断开"
                try:
                    os.close(self.fd)
                except OSError:
                    pass
                self.fd = None
                time.sleep(0.5)
                continue
            if not chunk:
                time.sleep(0.01)
                continue
            buf += chunk
            self._drain(buf, text)

    def _emit_complete_lines(self, text: bytearray) -> None:
        while True:
            n = text.find(b"\n")
            if n < 0:
                return
            line = bytes(text[:n + 1])
            del text[:n + 1]
            self._handle_text(line.decode("ascii", "replace"))

    def _drain(self, buf: bytearray, text: bytearray) -> None:
        while True:
            i1 = buf.find(b"OVF1")
            i2 = buf.find(b"OVF2")
            candidates = [x for x in (i1, i2) if x >= 0]
            i = min(candidates) if candidates else -1
            if i < 0:
                if len(buf) > 4:
                    text += buf[:-4]
                    del buf[:-4]
                    self._emit_complete_lines(text)
                return
            if i > 0:
                text += buf[:i]
                del buf[:i]
            self._emit_complete_lines(text)
            if len(buf) < 12:
                return
            w = int.from_bytes(buf[4:6], "little")
            h = int.from_bytes(buf[6:8], "little")
            n = int.from_bytes(buf[8:12], "little")
            magic = bytes(buf[:4])
            if magic == b"OVF1":
                valid = w == IMG_W and h == IMG_H and n == IMG_BYTES
            else:
                valid = w == OUT_W and h == OUT_H and 1 <= n <= OUT_BYTES + OUT_BYTES // 128 + 16
            if not valid:
                text += buf[:4]
                del buf[:4]
                continue
            have = max(0, len(buf) - 12)
            with self.lock:
                self.progress = min(99, int(have * 100 / n))
                self.progress_text = f"正在接收图像 {min(have, n)} / {n} 字节"
            if len(buf) < 12 + n:
                return
            payload = bytes(buf[12:12 + n])
            del buf[:12 + n]
            if magic == b"OVF2":
                try:
                    img = decode_ovf2(payload, w, h)
                except ValueError as exc:
                    with self.lock:
                        self.add_log("up", f"图像解压失败：{exc}")
                    continue
                self._handle_frame(payload, img)
            else:
                self._handle_frame(payload)


CENTER = Center()


class Handler(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
        return

    def _json(self, obj, code=200):
        data = json.dumps(obj).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        if self.path.startswith("/api/state"):
            self._json(CENTER.snapshot())
            return
        html = (HERE / "index.html").read_bytes()
        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Content-Length", str(len(html)))
        self.end_headers()
        self.wfile.write(html)

    def do_POST(self):
        n = int(self.headers.get("Content-Length", "0") or 0)
        raw = self.rfile.read(n) if n else b"{}"
        try:
            body = json.loads(raw.decode() or "{}")
        except json.JSONDecodeError:
            body = {}
        if self.path.startswith("/api/angle"):
            CENTER.request_angle(int(body.get("angle", 90)), "界面手动")
            self._json({"ok": True})
            return
        if self.path.startswith("/api/auto"):
            CENTER.set_auto(bool(body.get("enabled")))
            self._json({"ok": True})
            return
        self._json({"ok": False}, 404)


def main() -> None:
    t = threading.Thread(target=CENTER.run, daemon=True)
    t.start()
    httpd = ThreadingHTTPServer((HOST, HTTP_PORT), Handler)
    print(f"control center http://{HOST}:{HTTP_PORT}", flush=True)
    httpd.serve_forever()


if __name__ == "__main__":
    main()
