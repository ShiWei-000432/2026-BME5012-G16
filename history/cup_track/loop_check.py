#!/usr/bin/env python3
"""闭环数据交互检查。

板子持续发送 OVF1 图像帧，并在两帧之间打印 SERVO 角度。
电脑收到一帧后决定下一个角度，发回板子，再等板子回报同一个角度。

这一步只验证图像能上来、角度能下去、板子确认收到。
开始时并不知道杯子在哪，杯子识别成功与否不作为闭环是否成立的条件。
"""
from __future__ import annotations

import argparse
import os
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import cup_track as ct
import numpy as np

IMG_W, IMG_H, IMG_BYTES = ct.IMG_W, ct.IMG_H, ct.IMG_BYTES


class Stream:
    def __init__(self, fd: int):
        self.fd = fd
        self.buf = bytearray()
        self.text = bytearray()
        self.queue: list[tuple[str, object]] = []

    def _read_some(self) -> None:
        try:
            chunk = os.read(self.fd, 16384)
        except BlockingIOError:
            chunk = b""
        if chunk:
            self.buf += chunk
        else:
            time.sleep(0.01)

    def _pump(self) -> None:
        while True:
            i = self.buf.find(b"OVF1")
            if i < 0:
                if len(self.buf) > 4:
                    self.text += self.buf[:-4]
                    del self.buf[:-4]
                return
            if i > 0:
                self.text += self.buf[:i]
                del self.buf[:i]
            if len(self.buf) < 12:
                return
            w = int.from_bytes(self.buf[4:6], "little")
            h = int.from_bytes(self.buf[6:8], "little")
            n = int.from_bytes(self.buf[8:12], "little")
            if not (w == IMG_W and h == IMG_H and n == IMG_BYTES):
                self.text += self.buf[:4]
                del self.buf[:4]
                continue
            if len(self.buf) < 12 + n:
                return
            if self.text:
                self.queue.append(("text", self.text.decode("ascii", "replace")))
                self.text = bytearray()
            self.queue.append(("frame", bytes(self.buf[12:12 + n])))
            del self.buf[:12 + n]

    def next_event(self, timeout: float) -> tuple[str, object]:
        end = time.time() + timeout
        while time.time() < end:
            if self.queue:
                return self.queue.pop(0)
            before = len(self.buf)
            self._read_some()
            self._pump()
            if self.queue:
                return self.queue.pop(0)
            if len(self.buf) == before and self.text and b"OVF1" not in self.buf:
                # 没有新数据时不要把未完成文本提前交出去
                pass
        if self.text:
            out = self.text.decode("ascii", "replace")
            self.text = bytearray()
            return ("text", out)
        raise TimeoutError("超时，没有收到完整的一帧")


def servo_lines(text: str) -> list[str]:
    lines = []
    for line in text.replace("\r", "\n").split("\n"):
        line = line.strip()
        if "SERVO" in line or "OV7725" in line or line.startswith("ID ") or line.startswith("DATA "):
            lines.append(line)
    return lines


def run(port: str, steps: int, outdir: Path, flip: bool) -> int:
    outdir.mkdir(parents=True, exist_ok=True)
    fd = ct.open_serial(port)
    stream = Stream(fd)
    angle = 90
    search_i = 0
    rng = np.random.default_rng(17)
    frames = 0
    acks = 0
    commands = 0
    banner = False
    pending_cmd = None
    try:
        while frames < steps or pending_cmd is not None:
            if frames >= steps and pending_cmd is not None:
                # 最后再等回报，最多再收两帧的时间
                pass
            try:
                kind, data = stream.next_event(40)
            except TimeoutError as exc:
                print(str(exc), flush=True)
                break
            if kind == "text":
                text = str(data)
                if "OV7725 + SG90" in text:
                    banner = True
                for line in servo_lines(text):
                    print(line, flush=True)
                    if pending_cmd is not None and f"angle={pending_cmd}" in line and "SERVO" in line:
                        acks += 1
                        print(f"ack ok angle={pending_cmd}", flush=True)
                        pending_cmd = None
                if frames >= steps and pending_cmd is None:
                    break
                continue

            if frames >= steps:
                continue

            payload = bytes(data)
            frames += 1
            (outdir / f"loop_frame{frames-1}.bin").write_bytes(payload)
            img = ct.decode_rgb565(payload)
            img.save(outdir / f"loop_frame{frames-1}.png")
            scores = ct.score_regions(img, rng)
            nxt, search_i, where, reason = ct.decide(scores, angle, search_i, flip)
            bits = " ".join(
                f"{k}={scores[k][0]:.3f}/{scores[k][1]}" for k in ("left", "center", "right")
            )
            print(
                f"frame={frames-1} bytes={len(payload)} angle={angle} {bits} -> {nxt} {reason}",
                flush=True,
            )
            ct.send_angle(fd, nxt)
            commands += 1
            pending_cmd = nxt
            angle = nxt
            print(f"sent angle={nxt}", flush=True)
    finally:
        os.close(fd)

    print(
        f"summary frames={frames} commands={commands} acks={acks} banner={'yes' if banner else 'no'}",
        flush=True,
    )
    if frames >= 1 and commands >= 1 and acks >= 1:
        print("closed_loop=ok", flush=True)
        return 0
    print("closed_loop=incomplete", flush=True)
    return 1


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument("--port", default="/dev/cu.usbserial-120")
    p.add_argument("--steps", type=int, default=4)
    p.add_argument("--out", type=Path, default=HERE / "loop_out")
    p.add_argument("--flip", action="store_true")
    args = p.parse_args()
    raise SystemExit(run(args.port, args.steps, args.out, args.flip))


if __name__ == "__main__":
    main()
