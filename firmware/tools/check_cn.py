#!/usr/bin/env python3
"""检查字符串里的汉字是否都在上游 font_cn.c 字库里。

用法:
  python tools/check_cn.py "汉字串1" "汉字串2" ...
  python tools/check_cn.py --file some.c        # 扫描该文件所有汉字
"""
import re
import sys
import os

HERE = os.path.dirname(os.path.abspath(__file__))
FONT = os.path.join(HERE, "..", "src", "dango", "font_cn.c")

# font_cn.c 无 codepoint 的用 _codepoint 属性写死，直接抓十六进制
def load_glyphs():
    src = open(FONT, encoding="utf-8", errors="replace").read()
    return set(int(m.group(1), 16)
               for m in re.finditer(r"\.codepoint = 0x([0-9A-Fa-f]{4})", src))


def main():
    glyphs = load_glyphs()
    texts = []
    if len(sys.argv) > 2 and sys.argv[1] == "--file":
        body = open(sys.argv[2], encoding="utf-8").read()
        texts = [body]
    else:
        texts = sys.argv[1:]
    if not texts:
        print("no input")
        return 1
    base = 0xE000  # 私用区，给未收录字打标签
    missing = {}
    for t in texts:
        for ch in t:
            cp = ord(ch)
            if cp < 0x80:
                continue
            if cp not in glyphs and ch not in missing:
                missing[ch] = cp
    if missing:
        print("缺字 %d 个（字库 %d 字形）:" % (len(missing), len(glyphs)))
        for ch, cp in sorted(missing.items(), key=lambda kv: kv[1]):
            print("  %s U+%04X" % (ch, cp))
        return 1
    print("OK 全部收录（字库 %d 字形）" % len(glyphs))
    return 0


if __name__ == "__main__":
    sys.exit(main())
