# -*- coding: utf-8 -*-
"""解析 NVS 分区 dump：每个命名空间的占用、每条键的类型/长度、剩余空间。

用法：python nvs_report.py nvs_dump.bin [--ns dango]

NVS 页 = 4096B：32B header（state, seq, ver, crc）+ 126 × 32B entry
entry: ns(1) type(1) span(1) chunk(1) crc32(4) key(16) data(8)
真实 type 枚举（nvs_type_t）：0x01 U8 / 0x11 I8 / 0x02 U16 / 0x12 I16
  0x04 U32 / 0x14 I32 / 0x08 U64 / 0x18 I64 / 0x21 STR / 0x42 BLOB
页 state: 0xFFFFFFFF 空 / 0xFFFFFFFE 激活 / 0xFFFFFFFC 已擦除 / 0xFFFFFFF8 损坏
无效填充：条目首字节 0xFF（空洞）或 0xAA（回收残留）
"""
import struct
import sys

PAGE = 4096
ENT = 32
TYPES = {0x01: "U8", 0x11: "I8", 0x02: "U16", 0x12: "I16", 0x04: "U32",
         0x14: "I32", 0x08: "U64", 0x18: "I64", 0x21: "STR", 0x42: "BLOB"}
STATE = {0xFFFFFFFF: "空", 0xFFFFFFFE: "激活", 0xFFFFFFFC: "已擦除",
         0xFFFFFFF8: "损坏"}


def walk_page(p):
    """产出 (idx, ns, type, span, key, data8)。0xFF/0xAA 起即视为本页后续无效。"""
    e = 0
    while e < 126:
        off = 32 + e * ENT
        b0 = p[off]
        if b0 == 0xFF:
            break                                  # 空洞：本页到此为止
        ns, typ, span = p[off], p[off + 1], p[off + 2]
        if b0 == 0xAA or typ not in TYPES:         # 0xAA = 已删除条目的残留
            e += 1
            continue
        key = p[off + 8:off + 24].split(b"\x00")[0].decode("latin1")
        data = p[off + 24:off + 32]
        yield e, ns, typ, span, key, data
        e += max(1, span)


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else "nvs_dump.bin"
    only = sys.argv[sys.argv.index("--ns") + 1] if "--ns" in sys.argv else None
    data = open(path, "rb").read()

    rows = []
    for i in range(len(data) // PAGE):
        p = data[i * PAGE:(i + 1) * PAGE]
        if p == b"\xff" * PAGE:
            rows.append((i, 0xFFFFFFFF, 0, p))
        else:
            state, seq = struct.unpack_from("<II", p, 0)
            rows.append((i, state, seq, p))

    # 命名空间表：ns==0 页里的 U8 条目，key = 名字，data[0] = 分配的 ns id
    nsnames = {}
    for i, state, seq, p in rows:
        if state != 0xFFFFFFFE:
            continue
        for e, ns, typ, span, key, d in walk_page(p):
            if ns == 0 and typ == 0x01:
                nsnames[d[0]] = key
        break

    print(f"{'页':>2} {'状态':>6} {'seq':>6} {'有效条目':>8}")
    for i, state, seq, p in rows:
        n = len(list(walk_page(p))) if state == 0xFFFFFFFE else 0
        print(f"{i:>2} {STATE.get(state, hex(state)):>6} {str(seq) if seq else '':>6} {n:>8}")

    active = [(i, seq, p) for i, state, seq, p in rows if state == 0xFFFFFFFE]
    free = sum(1 for i, state, seq, p in rows if state == 0xFFFFFFFF)
    erased = sum(1 for i, state, seq, p in rows if state == 0xFFFFFFFC)
    print(f"\n激活 {len(active)} 页 / 空 {free} 页 / 已擦除 {erased} 页 / 共 {len(rows)} 页")
    print(f"可回收空间 ≈ {free * PAGE} B（空页）+ {erased * PAGE} B（可擦页）")

    detail = {}
    for i, seq, p in active:
        for e, ns, typ, span, key, d in walk_page(p):
            name = nsnames.get(ns, f"ns{ns}")
            if only and name != only:
                continue
            if typ == 0x42:                       # BLOB 头：d[0:4] = 长度+1
                size = int.from_bytes(d[:4], "little") - 1
                detail.setdefault(name, {})[key] = ("BLOB", size, span, i)
            elif typ != 0x10:
                detail.setdefault(name, {})[key] = (TYPES[typ], 8, span, i)

    tot_all = 0
    for name in sorted(detail):
        print(f"\n== {name}  ({len(detail[name])} 键) ==")
        t = 0
        for key in sorted(detail[name]):
            typ, size, span, pi = detail[name][key]
            t += span * ENT
            print(f"   {key:<18} {typ:<5} {size:>6} B  span={span:<4} 页{pi}")
        print(f"   -- 小计 {t} B")
        tot_all += t

    print(f"\n条目总占用 ≈ {tot_all} B / 分区 {len(data)} B（{100.0*tot_all/len(data):.1f}%）")


if __name__ == "__main__":
    main()
