#!/usr/bin/env python3
"""把上游 generated_sprites.c 转成本机能用的 RLE 资源。

上游那套精灵是 95 张、原始像素 5.3MB 的 C 数组。5.3MB 直接编进 flash 放不下
（app 分区只剩 700KB 左右），但 RLE 之后只要 260KB —— 4.9%。

产物（写到 src/dango/sprites_data.c）：
  · s_rle[]     —— 全部精灵顺序拼接的 RLE 数据，放 flash
  · s_spr[]     —— 每张的 宽/高/偏移 目录
  · 符号定义     —— g_sprite_room / g_sprites_dino[3][4] ... 与上游 sprites.h 同名，
                   但不再是 const，由 sprites_init() 在启动时解压填充
  · sprites_init() —— 一次性从 PSRAM 划出 5.3MB 解压全部；失败则全部留空指针，
                   上游的 display_sprite 有 NULL 保护，界面只是没有图不会崩。

为什么不在绘制时现解压：ui_travel.c 会按任意 (x,y) 裁剪缩放取像素，RLE 随机访问
等于每次 O(n) 解码。解压一次常驻 PSRAM 反而最省事，8MB 里用掉 5.3MB。
"""
import io
import os
import re
import sys

SRC = sys.argv[1] if len(sys.argv) > 1 else \
    r"C:\Users\rk\AppData\Local\Temp\digipet_src\main\ui\generated_sprites.c"
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..",
                   "src", "dango", "sprites_data.c")

text = io.open(SRC, encoding="utf-8", errors="ignore").read()

# ---------------------------------------------------------------- 单张精灵
spat = re.compile(
    r"(?:static\s+)?const sprite_image_t\s+(\w+)\s*=\s*\{\s*"
    r"\.width\s*=\s*(\d+)\s*,\s*"
    r"\.height\s*=\s*(\d+)\s*,\s*"
    r"\.pixels\s*=\s*\(const uint16_t\[\]\)\s*\{(.*?)\}\s*,?\s*\}", re.S)

order = []          # 出现顺序，决定 s_spr[] 下标
sprites = {}        # name -> (w, h, [px])
for m in spat.finditer(text):
    name, w, h, body = m.group(1), int(m.group(2)), int(m.group(3)), m.group(4)
    vals = re.findall(r"0x([0-9A-Fa-f]{4})", body)
    px = [int(v, 16) for v in vals][: w * h]
    if len(px) < w * h:
        px += [0] * (w * h - len(px))
    # 同名重复定义（上游有 g_sprites_egg[] 与 g_sprite_egg_* 两套）以第一次为准
    if name in sprites:
        continue
    sprites[name] = (w, h, px)
    order.append(name)

# ---------------------------------------------------------------- 数组组装
# const sprite_image_t g_sprites_dino[3][4] = { {a,b,c,d}, ... };
# const sprite_image_t g_sprites_action[]   = { a, b, ... };
apat = re.compile(
    r"const sprite_image_t\s+(g_sprites_\w+)\s*(\[[^;=]*\])\s*=\s*\{(.*?)\n\};", re.S)

arrays = []         # (name, dims_string, [[names...], ...])
for m in apat.finditer(text):
    name, dims, body = m.group(1), m.group(2), m.group(3)
    rows = []
    if "{" in body:                      # 多维
        for row in re.findall(r"\{([^{}]*)\}", body):
            rows.append([t.strip() for t in row.split(",") if t.strip()])
    else:
        rows.append([[t.strip() for t in body.split(",") if t.strip()]])
    if rows and rows[0] and isinstance(rows[0][0], list):
        rows = rows[0]
    # 上游写的是 []（长度由初始化列表决定）。本工程里这几个数组是"先声明、后逐个
    # 赋值"，无长度的 tentative definition 会被 GCC 当成 1 个元素 —— 后面写第 2..N 个
    # 就是静默越界踩内存。所以这里把长度固化成初始化列表的实际个数。
    if dims.replace(" ", "") == "[]":
        n = sum(len(r) for r in rows) if rows and isinstance(rows[0], list) else len(rows)
        dims = "[%d]" % n
    arrays.append((name, dims, rows))

# ---------------------------------------------------------------- RLE
blob = bytearray()
table = []          # (name, w, h, offset)

for name in order:
    w, h, px = sprites[name]
    off = len(blob)
    i = 0
    n = len(px)
    while i < n:
        c = px[i]
        r = 1
        while i + r < n and px[i + r] == c and r < 255:
            r += 1
        blob += bytes((r, c & 0xFF, c >> 8))
        i += r
    table.append((name, w, h, off))

raw_total = sum(w * h for _, w, h, _ in table)
idx_of = {name: i for i, (name, _, _, _) in enumerate(table)}


def carray(data, per=20):
    out = []
    for i in range(0, len(data), per):
        out.append("    " + ",".join("0x%02X" % b for b in data[i:i + per]) + ",")
    return "\n".join(out)


# ---------------------------------------------------------------- 输出
o = io.StringIO()
w = o.write
w("/* 自动生成：tools/gen_sprites.py，不要手改。\n"
  " * 上游 95 张精灵、原始像素 %.2f MB，RLE 后 %.0f KB。\n"
  " * 启动时 sprites_init() 从 PSRAM 划一块整池解压，符号与上游 sprites.h 同名。 */\n"
  "#include <stdint.h>\n#include <string.h>\n#include <stdio.h>\n"
  "#include <esp_heap_caps.h>\n"
  "#include \"sprites.h\"\n\n" % (raw_total / 1048576.0, len(blob) / 1024.0))

w("typedef struct { uint16_t w, h; uint32_t off; } sprd_t;\n\n")
w("static const uint8_t s_rle[] = {\n%s\n};\n\n" % carray(blob))
w("static const sprd_t s_spr[] = {\n")
for name, sw, sh, off in table:
    w("    {%d, %d, %d},\n" % (sw, sh, off))
w("};\n\nstatic uint16_t *s_pool;\nstatic uint32_t s_cursor;\n\n")

# 符号定义（非 const，运行期填）
for name in order:
    w("sprite_image_t %s;\n" % name)
for name, dims, rows in arrays:
    w("sprite_image_t %s%s;\n" % (name, dims))
w("\n")

w("static void spr_load(sprite_image_t *dst, int idx)\n{\n"
  "    const sprd_t *e = &s_spr[idx];\n"
  "    dst->width = e->w;  dst->height = e->h;\n"
  "    uint16_t *px = s_pool + s_cursor;\n"
  "    dst->pixels = px;\n"
  "    uint32_t n = (uint32_t)e->w * e->h, i = 0;\n"
  "    uint32_t p = e->off;\n"
  "    while (i < n) {\n"
  "        uint8_t cnt = s_rle[p];\n"
  "        uint16_t c = (uint16_t)(s_rle[p + 1] | (s_rle[p + 2] << 8));\n"
  "        p += 3;\n"
  "        if (cnt > n - i) cnt = (uint8_t)(n - i);\n"
  "        for (uint8_t k = 0; k < cnt; k++) px[i++] = c;\n"
  "    }\n"
  "    s_cursor += n;\n"
  "}\n\n")

w("bool sprites_init(void)\n{\n"
  "    if (s_pool) return true;\n"
  "    s_pool = (uint16_t *)heap_caps_malloc((size_t)%d * 2, MALLOC_CAP_SPIRAM);\n"
  "    if (!s_pool) {\n"
  "        printf(\"[SPR] PSRAM pool alloc failed\\n\");\n"
  "        return false;\n"
  "    }\n"
  "    s_cursor = 0;\n" % raw_total)

for i, name in enumerate(order):
    w("    spr_load(&%s, %d);\n" % (name, i))

for name, dims, rows in arrays:
    for r, row in enumerate(rows):
        for c, cell in enumerate(row):
            if cell in idx_of:
                if len(rows) == 1 and "][" not in dims:
                    w("    %s[%d] = %s;\n" % (name, c, cell))
                elif r < len(row):
                    w("    %s[%d][%d] = %s;\n" % (name, r, c, cell))
w('    printf("[SPR] ' + str(len(table)) + ' sprites, %.2f MB in PSRAM, free=%u\\n",\n'
  '                  (double)' + str(raw_total) + ' / 1048576.0,\n'
  '                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));\n'
  '    return true;\n}\n')

io.open(OUT, "w", encoding="utf-8", newline="\n").write(o.getvalue())

# sprites.h：extern 非 const
h = io.StringIO()
h.write("#pragma once\n\n#include <stdint.h>\n#include <stdbool.h>\n\n"
        "typedef struct {\n    uint16_t width;\n    uint16_t height;\n"
        "    const uint16_t *pixels;\n} sprite_image_t;\n\n")
for name in order:
    h.write("extern sprite_image_t %s;\n" % name)
for name, dims, rows in arrays:
    h.write("extern sprite_image_t %s%s;\n" % (name, dims))
h.write("\n/* 解压全部精灵到 PSRAM；返回 false 表示内存不足（界面无图但可运行）。 */\n"
        "bool sprites_init(void);\n")
io.open(os.path.join(os.path.dirname(OUT), "sprites.h"), "w",
        encoding="utf-8", newline="\n").write(h.getvalue())

print("sprites=%d arrays=%d" % (len(table), len(arrays)))
print("raw=%.2f MB  rle=%.0f KB  c-file=%.0f KB"
      % (raw_total / 1048576.0, len(blob) / 1024.0, len(o.getvalue()) / 1024.0))
for name, dims, rows in arrays:
    print("  %s%s -> %d 行 x %d" % (name, dims, len(rows), len(rows[0])))
