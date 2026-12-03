#!/usr/bin/env python3
"""把上游 generated_sprites.c 拆成可外置的资源。

输出：
  sprites_raw.bin   —— 按出现顺序拼接的 RGB565 像素（小端）
  sprites_raw.txt   —— 每行：名字 宽 高 字节偏移 字节数
  sprites_rle.bin   —— RLE 压缩后的数据（同一顺序）
并打印压缩率，用来判断能不能塞进 flash / PSRAM。
"""
import io
import os
import re
import struct
import sys

SRC = sys.argv[1] if len(sys.argv) > 1 else \
    r"C:\Users\rk\AppData\Local\Temp\digipet_src\main\ui\generated_sprites.c"
OUT = sys.argv[2] if len(sys.argv) > 2 else \
    r"C:\Users\rk\WorkBuddy\weixue_esp32_v2.6.2\firmware\tools\assets"

os.makedirs(OUT, exist_ok=True)

text = io.open(SRC, encoding="utf-8", errors="ignore").read()

# const sprite_image_t NAME = { .width = W, .height = H, .pixels = (const uint16_t[]){ ... } };
pat = re.compile(
    r"const sprite_image_t\s+(\w+)\s*=\s*\{\s*"
    r"\.width\s*=\s*(\d+)\s*,\s*"
    r"\.height\s*=\s*(\d+)\s*,\s*"
    r"\.pixels\s*=\s*\(const uint16_t\[\]\)\s*\{(.*?)\}\s*,?\s*\}",
    re.S)

raw = open(os.path.join(OUT, "sprites_raw.bin"), "wb")
rle = open(os.path.join(OUT, "sprites_rle.bin"), "wb")
index = open(os.path.join(OUT, "sprites_raw.txt"), "w", encoding="utf-8")

n = 0
tot_raw = 0
tot_rle = 0
rows = []

for m in pat.finditer(text):
    name, w, h, body = m.group(1), int(m.group(2)), int(m.group(3)), m.group(4)
    vals = re.findall(r"0x[0-9A-Fa-f]{4}", body)
    px = [int(v, 16) for v in vals]
    if len(px) < w * h:
        print("SHORT", name, len(px), w * h)
        px += [0] * (w * h - len(px))
    px = px[:w * h]

    data = struct.pack("<%dH" % len(px), *px)
    off = raw.tell()
    raw.write(data)

    # 简易 RLE：count(1B, 1..255) + color(2B)
    out = bytearray()
    i = 0
    while i < len(px):
        c = px[i]
        r = 1
        while i + r < len(px) and px[i + r] == c and r < 255:
            r += 1
        out += bytes((r, c & 0xFF, c >> 8))
        i += r
    rle.write(bytes(out))

    rows.append((name, w, h, off, len(data), len(out)))
    tot_raw += len(data)
    tot_rle += len(out)
    n += 1

raw.close()
rle.close()

index.write("# name w h offset bytes rle_bytes\n")
for r in rows:
    index.write("%s %d %d %d %d %d\n" % r)
index.close()

print("sprites=%d" % n)
print("raw  = %.2f MB" % (tot_raw / 1048576.0))
print("rle  = %.2f MB  (%.1f%%)" % (tot_rle / 1048576.0, 100.0 * tot_rle / max(tot_raw, 1)))
print("biggest:")
for r in sorted(rows, key=lambda x: -x[4])[:8]:
    print("  %-28s %3dx%-3d %7.1f KB -> rle %6.1f KB" %
          (r[0], r[1], r[2], r[4] / 1024.0, r[5] / 1024.0))
