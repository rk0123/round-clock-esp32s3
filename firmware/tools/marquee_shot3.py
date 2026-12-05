# -*- coding: utf-8 -*-
"""走马灯验收（第三部分）：短文本仍居中、翻页正常、并清掉测试用的待办。

用法：python marquee_shot3.py COM12 preview/mq
"""
import sys
import time
from capture_frame import open_port, grab, save, send


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else "COM12"
    stem = sys.argv[2] if len(sys.argv) > 2 else "preview/mq3"
    s = open_port(port)
    time.sleep(1.5)

    send(s, "PAGE 13")
    time.sleep(0.6)
    send(s, "TAP 180 285")          # 下一页
    time.sleep(0.8)
    fb = grab(s)
    if fb:
        save(fb, "%s_page2.png" % stem)

    # 桌宠：短命令行应保持居中、不滚动
    send(s, "PAGE 11")
    time.sleep(0.5)
    send(s, "PETJSON " + '{"running":1,"total":3,"done":2,'
                         '"prompt":{"id":"req_short","tool":"Read","hint":"short.txt"}}')
    time.sleep(1.0)
    for i in range(2):
        fb = grab(s)
        if fb:
            save(fb, "%s_petshort_%d.png" % (stem, i + 1))
        time.sleep(1.6)
    s.close()


if __name__ == "__main__":
    main()
