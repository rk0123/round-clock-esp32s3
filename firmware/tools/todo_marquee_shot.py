# -*- coding: utf-8 -*-
"""待办走马灯验收：加几条超长待办 → 切到待办页 → 连续抓帧看文字是否真的在滚。

用法：
    python todo_marquee_shot.py COM12 preview/todo

一次连接做完所有事（反复 open 会让 USB-CDC 复位），抓 3 帧：
t0（起点停留）→ t0+2.0s → t0+4.0s，三帧的文字横向偏移应该递增。
"""
import sys
import time
from capture_frame import open_port, grab, save, send

# 96 字节上限 ≈ 32 个汉字
LONG = [
    "把项目里所有引用旧版本号的地方都改成 3.0 并重新生成发布说明文档 @+3",
    "给录音列表加上按时间倒序分页，每页 5 条，右滑删除",
    "检查一下 Wi-Fi 重连逻辑，别再出现连不上就一直卡住的情况了",
]


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else "COM12"
    stem = sys.argv[2] if len(sys.argv) > 2 else "preview/todo"
    s = open_port(port)
    time.sleep(1.5)
    for t in LONG:
        send(s, "TODOADD " + t)
        time.sleep(0.5)
    send(s, "TODOS")
    time.sleep(0.4)
    send(s, "PAGE 13")
    time.sleep(1.0)
    for i, wait in enumerate((0.0, 2.0, 2.0)):
        time.sleep(wait)
        fb = grab(s)
        if fb is None:
            print("第 %d 帧抓取失败" % (i + 1))
            continue
        save(fb, "%s_%d.png" % (stem, i + 1))
    s.close()


if __name__ == "__main__":
    main()
