# -*- coding: utf-8 -*-
"""走马灯验收（第二部分）：待办「设置期限」子页 + 桌面伙伴待授权长命令行。

用法：python marquee_shot2.py COM12 preview/mq
"""
import sys
import time
from capture_frame import open_port, grab, save, send

PET_JSON = ('{"running":1,"total":3,"done":2,'
            '"prompt":{"id":"req_long","tool":"mcp__agent-mail__SendMessage",'
            '"hint":"/c/Users/rk/WorkBuddy/alpha/beta/gamma/delta/README.md --limit 20"}}')


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else "COM12"
    stem = sys.argv[2] if len(sys.argv) > 2 else "preview/mq"
    s = open_port(port)
    time.sleep(1.5)

    # 1) 待办页 → 点第一条的期限区，进「设置期限」子页
    send(s, "PAGE 13")
    time.sleep(0.8)
    send(s, "TAP 250 100")
    time.sleep(0.8)
    for i in range(2):
        fb = grab(s)
        if fb:
            save(fb, "%s_dl_%d.png" % (stem, i + 1))
        time.sleep(2.2)

    # 2) 桌面伙伴：长工具名 + 长命令行
    send(s, "PAGE 11")
    time.sleep(0.6)
    send(s, "PETJSON " + PET_JSON)
    time.sleep(1.2)
    for i in range(2):
        fb = grab(s)
        if fb:
            save(fb, "%s_pet_%d.png" % (stem, i + 1))
        time.sleep(2.4)
    s.close()


if __name__ == "__main__":
    main()
