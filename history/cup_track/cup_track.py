#!/usr/bin/env python3
"""电脑端闭环：读取 OV7725 的 OVF1 帧，用课程项目的杯子识别，再把舵机角度发回核心板。

目标固定为杯子。当前画面分成左、中、右三块，各自缩成 16×16 后打分。
某一侧达到“有目标”阈值时，朝那一侧转一小步；中间最高则保持。
三块都没有杯子时，按 60、75、90、105、120 度依次搜索。

方向约定：舵机角度增大，镜头转向画面右侧。如果实物方向相反，运行时加 --flip。
"""
from __future__ import annotations

import argparse
import os
import sys
import termios
import time
from pathlib import Path

import numpy as np
from PIL import Image, ImageOps

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "biv"))

from target_recognition import classify_target, recognize_target
from vision_simulator import VisionConfig, degrade_patch

IMG_W, IMG_H = 320, 240
IMG_BYTES = IMG_W * IMG_H * 2
ANGLE_MIN, ANGLE_MAX = 45, 135
STEP = 10
SEARCH = (60, 75, 90, 105, 120)
TARGET = "cup"


def decode_rgb565(payload: bytes) -> Image.Image:
    a = np.frombuffer(payload, dtype=np.uint8).reshape(IMG_H, IMG_W, 2).astype(np.uint16)
    b0, b1 = a[:, :, 0], a[:, :, 1]  # 高字节在前
    r = (b0 >> 3) & 0x1F
    g = ((b0 & 0x07) << 3) | (b1 >> 5)
    b = b1 & 0x1F
    rgb = np.dstack([
        (r << 3) | (r >> 2),
        (g << 2) | (g >> 4),
        (b << 3) | (b >> 2),
    ]).astype(np.uint8)
    return Image.fromarray(rgb, "RGB")


def observe(im: Image.Image, rng: np.random.Generator, vc: VisionConfig) -> np.ndarray:
    patch = ImageOps.pad(im, (60, 60), method=Image.Resampling.LANCZOS, color=(235, 235, 235))
    return degrade_patch(patch, vc, rng)


def score_regions(img: Image.Image, rng: np.random.Generator) -> dict[str, tuple[float, str]]:
    vc = VisionConfig()
    w, h = img.size
    boxes = {
        "left": (0, 0, w // 3, h),
        "center": (w // 3, 0, 2 * w // 3, h),
        "right": (2 * w // 3, 0, w, h),
    }
    out = {}
    for name, box in boxes.items():
        obs = observe(img.crop(box), rng, vc)
        score = float(recognize_target(obs, target=TARGET, vision_config=vc))
        out[name] = (score, classify_target(score, target=TARGET))
    return out


def clamp(angle: int) -> int:
    return max(ANGLE_MIN, min(ANGLE_MAX, angle))


def decide(scores: dict[str, tuple[float, str]], angle: int, search_i: int, flip: bool):
    hits = {k: v[0] for k, v in scores.items() if v[1] == "target"}
    if hits:
        best = max(hits, key=hits.get)
        if best == "center":
            return angle, search_i, "center", "杯子在中间，保持"
        direction = -1 if best == "left" else 1
        if flip:
            direction = -direction
        nxt = clamp(angle + direction * STEP)
        side = "左" if best == "left" else "右"
        return nxt, search_i, best, f"杯子偏{side}，转到 {nxt}"
    nxt = SEARCH[search_i % len(SEARCH)]
    search_i += 1
    if nxt == angle:
        nxt = SEARCH[search_i % len(SEARCH)]
        search_i += 1
    return nxt, search_i, "search", f"没有确认杯子，搜索转到 {nxt}"


def open_serial(port: str) -> int:
    fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    attrs = termios.tcgetattr(fd)
    attrs[0] = 0
    attrs[1] = 0
    attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
    attrs[3] = 0
    attrs[4] = termios.B115200
    attrs[5] = termios.B115200
    termios.tcsetattr(fd, termios.TCSANOW, attrs)
    termios.tcflush(fd, termios.TCIFLUSH)
    return fd


def read_frame(fd: int, timeout: float = 40.0) -> bytes:
    buf = bytearray()
    end = time.time() + timeout
    while time.time() < end:
        try:
            chunk = os.read(fd, 16384)
        except BlockingIOError:
            chunk = b""
        if chunk:
            buf += chunk
        else:
            time.sleep(0.01)
        i = buf.find(b"OVF1")
        if i < 0:
            if len(buf) > 8192:
                del buf[:-4]
            continue
        if i > 0:
            del buf[:i]
        if len(buf) < 12:
            continue
        w = int.from_bytes(buf[4:6], "little")
        h = int.from_bytes(buf[6:8], "little")
        n = int.from_bytes(buf[8:12], "little")
        if not (w == IMG_W and h == IMG_H and n == IMG_BYTES):
            del buf[:4]
            continue
        if len(buf) < 12 + n:
            continue
        return bytes(buf[12:12 + n])
    raise TimeoutError("超时，没有收到完整的一帧")


def send_angle(fd: int, angle: int) -> None:
    os.write(fd, f"{angle}\r\n".encode())


def run_offline(path: Path, angle: int, flip: bool) -> None:
    payload = path.read_bytes()
    if len(payload) != IMG_BYTES:
        raise SystemExit(f"{path} 长度是 {len(payload)}，不是 {IMG_BYTES}")
    img = decode_rgb565(payload)
    rng = np.random.default_rng(17)
    scores = score_regions(img, rng)
    nxt, _, where, reason = decide(scores, angle, 0, flip)
    print(f"frame={path}")
    for name in ("left", "center", "right"):
        s, label = scores[name]
        print(f"{name}: cup={s:.3f} {label}")
    print(f"angle={angle} next={nxt} where={where} {reason}")


def run_live(port: str, steps: int, flip: bool) -> None:
    fd = open_serial(port)
    angle = 90
    search_i = 0
    rng = np.random.default_rng(17)
    try:
        send_angle(fd, angle)
        for step in range(steps):
            payload = read_frame(fd)
            img = decode_rgb565(payload)
            scores = score_regions(img, rng)
            nxt, search_i, where, reason = decide(scores, angle, search_i, flip)
            bits = " ".join(f"{k}={scores[k][0]:.3f}/{scores[k][1]}" for k in ("left", "center", "right"))
            print(f"step={step} angle={angle} {bits} -> {nxt} {reason}", flush=True)
            if nxt != angle:
                send_angle(fd, nxt)
                angle = nxt
                time.sleep(0.6)
    finally:
        os.close(fd)


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument("--frame", type=Path, help="离线检查一帧原始 RGB565")
    p.add_argument("--port", default="/dev/cu.usbserial-120")
    p.add_argument("--steps", type=int, default=6)
    p.add_argument("--angle", type=int, default=90)
    p.add_argument("--flip", action="store_true")
    args = p.parse_args()
    if args.frame:
        run_offline(args.frame, args.angle, args.flip)
    else:
        run_live(args.port, args.steps, args.flip)


if __name__ == "__main__":
    main()
