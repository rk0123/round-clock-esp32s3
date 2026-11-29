# -*- coding: utf-8 -*-
"""把上游 digipet_-esp32 的 PNG 像素素材转成本工程能直接烧进 Flash 的 RGB565 数组。

上游的 generated_sprites.c 有 24MB 源码（240x240 全屏背景 + 每个像素写成 "0x8F7B, "），
16MB Flash / 5MB app 分区根本塞不下。这里只挑主页真正要用的几张，按 RGBA 的 alpha
把透明像素写成色键 0xF81F（上游 display_sprite() 就是拿这个值跳过不画的）。

用法：
    python png2sprite.py <上游仓库根> <输出 .h>
"""
import os
import sys
from PIL import Image

KEY = 0xF81F   # 透明色键，与上游 display_sprite() 一致


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def load(path):
    im = Image.open(path).convert('RGBA')
    w, h = im.size
    px = im.load()
    out = []
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            out.append(KEY if a < 128 else rgb565(r, g, b))
    return w, h, out


def emit(f, name, w, h, data, wrap=12):
    f.write("static const uint16_t %s[%d] = {\n" % (name, len(data)))
    for i in range(0, len(data), wrap):
        f.write("  " + ",".join("0x%04X" % v for v in data[i:i + wrap]) + ",\n")
    f.write("};\n\n")


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else '.'
    dst = sys.argv[2] if len(sys.argv) > 2 else 'pet_sprites.h'
    sp = os.path.join(src, 'assets', 'sprites')

    # (变量名, 相对文件, 说明)
    jobs = [
        ('DGS_room',    'room_bg.png',      '房间背景 240x136'),
        ('DGS_eggs',    'eggs.png',         '三颗蛋 每个 34x44'),
        ('DGS_actions', 'action_icons.png', '功能图标 4x3 每格 32x32'),

    ]
    # 12 帧团子：行 = 路线（平衡/温柔/战斗），列 = 阶段（白/软/星/王）
    for r in range(3):
        for c in range(4):
            jobs.append(('DGS_dango_%d_%d' % (r, c), 'dango_%d_%d.png' % (r, c),
                         '团子 路线%d 阶段%d' % (r, c)))

    # 诊所 / 病房是全屏场景（240x240），放在 assets/scenes 而不是 sprites
    for name, rel, note in [('DGS_clinic', 'clinic.png', '诊所全屏'),
                            ('DGS_ward', 'hospital_ward.png', '病房全屏')]:
        p2 = os.path.join(src, 'assets', 'scenes', rel)
        if os.path.exists(p2):
            jobs.append((name, os.path.join('..', 'scenes', rel), note))

    with open(dst, 'w', encoding='utf-8', newline='\n') as f:
        f.write("// 自动生成，勿手改 —— tools/png2sprite.py\n")
        f.write("// 素材来自 gitee.com/weixiaoyixiahaha/digipet_-esp32（开源），\n")
        f.write("// 原图就是 240x240 像素风，这里 1:1 取像素，不做任何缩放/重绘。\n")
        f.write("// 透明像素写 0xF81F 色键，与上游 display_sprite() 行为一致。\n")
        f.write("#pragma once\n#include <stdint.h>\n\n")
        total = 0
        for name, rel, note in jobs:
            p = os.path.join(sp, rel) if not rel.startswith('..') else os.path.join(src, 'assets', rel[3:])
            if not os.path.exists(p):
                print('MISS %s' % rel)
                continue
            w, h, data = load(p)
            f.write("// %s  %dx%d\n" % (note, w, h))
            emit(f, name, w, h, data)
            total += len(data)
            print('%-18s %3dx%-3d %6d px' % (rel, w, h, len(data)))
    print('total %d px = %.0f KB RGB565' % (total, total * 2 / 1024.0))


if __name__ == '__main__':
    main()
