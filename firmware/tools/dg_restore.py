# -*- coding: utf-8 -*-
"""把一个二进制文件灌进设备的 save_pet_roster（存档抢救用）。

用法：python dg_restore.py COM12 pet_roster_recovered.bin

设备端：DGPUTB 清缓冲 / DGPUTD <hex> 追加 / DGPUTE 写入。
每条命令发完必须等到 "[PUT] N bytes buffered" 且 N == 预期累积值，否则整份重发
—— USB-CDC 接收缓冲只有几百字节，主循环忙的时候会丢字符。
"""
import re
import sys
import time
from capture_frame import open_port

PER_CMD = 120          # 每条命令 120 字节（240 个 hex 字符）
RE = re.compile(r"\[PUT\]\s*(\d+) bytes buffered")


def wait_for(ser, pat, timeout=1.2):
    buf = b""
    end = time.time() + timeout
    while time.time() < end:
        n = ser.in_waiting
        if n:
            buf += ser.read(n)
            m = pat.search(buf.decode("utf-8", "replace"))
            if m:
                return m
        else:
            time.sleep(0.01)
    return None


def clear(ser):
    ser.write(b"DGPUTB\n")
    ser.flush()
    time.sleep(0.35)
    ser.reset_input_buffer()


def transfer(ser, data):
    clear(ser)
    total = 0
    steps = list(range(0, len(data), PER_CMD))
    i = 0
    while i < len(steps):
        off = steps[i]
        seg = data[off:off + PER_CMD]
        want = total + len(seg)
        ser.write(("DGPUTD " + seg.hex().upper() + "\n").encode())
        ser.flush()
        m = wait_for(ser, RE)
        got = int(m.group(1)) if m else -1
        if got != want:
            print(f"  @{off} got {got}, want {want} -> restart")
            return False
        total = want
        print(f"  {total}/{len(data)} B")
        i += 1
    return True


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else "COM12"
    path = sys.argv[2] if len(sys.argv) > 2 else "pet_roster_recovered.bin"
    data = open(path, "rb").read()
    print(f"{path}: {len(data)} bytes")

    ser = open_port(port, 921600)
    ser.reset_input_buffer()
    time.sleep(0.5)

    for attempt in range(3):
        if transfer(ser, data):
            break
        print(f"retry whole file ({attempt + 1}/3)")
    else:
        print("FAILED")
        ser.close()
        return 1

    ser.write(b"DGPUTE\n")
    ser.flush()
    time.sleep(0.8)
    out = ser.read(ser.in_waiting or 0).decode("utf-8", "replace")
    print(out.strip() or "(no reply)")
    ser.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
