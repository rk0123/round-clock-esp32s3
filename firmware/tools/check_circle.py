# -*- coding: utf-8 -*-
"""圆屏越界自检。

这块屏是 360x360 的圆，物理可视区是半径 R=180 的圆。framebuffer 是整幅
360x360 方图，所以**画到 r>180 的内容在屏幕上根本看不见**，但在抓帧里还在。
于是「圆外有没有非背景像素」就是「有没有元素被圆玻璃裁掉」的判据。

用法：
    python check_circle.py a.png [b.png ...] [--r 180]

退出码 1 = 检出越界。
"""
import sys
import math
from PIL import Image

R = 180.0
TOL = 2          # 允许圆边 2px 抗锯齿


def analyze(path, r=R):
    im = Image.open(path).convert('RGB')
    w, h = im.size
    if (w, h) != (360, 360):
        print(f'{path}: 尺寸 {w}x{h}，不是 360x360')
    px = im.load()
    cx = cy = 180.0

    # 圆外区域应有的颜色：取四角中位，作为"背景"
    corners = [px[2, 2], px[w - 3, 2], px[2, h - 3], px[w - 3, h - 3]]
    bg = tuple(sorted(c[i] for c in corners)[1] for i in range(3))

    out = []
    for y in range(h):
        dy = y - cy
        for x in range(w):
            dx = x - cx
            if dx * dx + dy * dy <= (r + TOL) ** 2:
                continue
            c = px[x, y]
            if max(abs(c[0] - bg[0]), abs(c[1] - bg[1]), abs(c[2] - bg[2])) > 12:
                out.append((x, y, c))

    print(f'--- {path}')
    print(f'    圆外背景色 {bg}，越界像素 {len(out)}')
    if out:
        xs = [p[0] for p in out]
        ys = [p[1] for p in out]
        print(f'    包围盒 x {min(xs)}..{max(xs)}  y {min(ys)}..{max(ys)}')
        # 按象限给几个代表点，方便定位是哪块画上去了
        seen = set()
        for x, y, c in out:
            q = (0 if x < 180 else 1, 0 if y < 180 else 1)
            if q in seen:
                continue
            seen.add(q)
            d = math.hypot(x - cx, y - cy)
            print(f'    象限{q} 例 ({x},{y}) rgb{c} r={d:.1f}')
    return len(out)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    r = R
    for a in sys.argv[1:]:
        if a.startswith('--r'):
            r = float(a.split('=', 1)[1]) if '=' in a else R
    if not args:
        print(__doc__)
        return 2
    bad = 0
    for p in args:
        bad += analyze(p, r)
    print('RESULT:', 'PASS 圆内干净' if bad == 0 else f'FAIL {bad} 个像素越界')
    return 0 if bad == 0 else 1


if __name__ == '__main__':
    sys.exit(main())
