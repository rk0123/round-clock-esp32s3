# -*- coding: utf-8 -*-
"""把中文 i18n 里的按键提示统一成屏幕上的那颗「确定」键。

上游 compact 提示全是 "OK进入/OK喂食/长按OK返回"，而圆屏上画的虚拟键叫「确定」，
两边对不上。这里按 key 精确改写 s_chinese 段，并顺带用 shim 的排版规则
（CJK 16+1、ASCII 8+1）算宽度，超过 240 画布的直接报出来。
"""
import re
import sys

PATH = "src/dango/i18n.c"

# key -> 新中文
MAP = {
    "I18N_FEED_CATEGORY_HINT_COMPACT": "选分类 确定进入 长按返回",
    "I18N_FEED_ITEM_HINT_COMPACT": "选食物 确定喂食 长按返回",
    "I18N_CLEAN_PAGE_HINT_COMPACT": "确定开始洗澡 长按返回",
    "I18N_SHOP_COMPACT_CATEGORY_HINT": "选分类 确定进入",
    "I18N_SHOP_COMPACT_ITEM_HINT": "选商品 确定购买 长按返回",
    "I18N_INTERACT_HINT_COMPACT": "选择 确定互动 长按菜单",
    "I18N_PARKOUR_HINT_RUN_COMPACT": "换道 确定跳跃 长按菜单",
    "I18N_PARKOUR_HINT_SELECT_COMPACT": "选赛道 确定开始 长按菜单",
    "I18N_FLAPPY_READY_COMPACT": "确定起飞 左键加速 右键冲刺",
    "I18N_RHYTHM_HINT_COMPACT": "左右键 确定 长按菜单",
    "I18N_HOME_HINT_COMPACT": "选择 确定进入 长按菜单",
    "I18N_MENU_HINT_COMPACT": "选择 确定调整 长按返回",
    "I18N_COLLECTION_HINT_COMPACT": "确定查看 长按菜单",
    "I18N_TRAVEL_SHOP_HINT_COMPACT": "选择 确定购买 长按返回",
    "I18N_TRAVEL_REPORT_HINT_COMPACT": "翻页 长按确定已读返回",
    "I18N_WORK_CENTER_HINT_COMPACT": "确定开班 长按菜单",
    "I18N_COMPACT_MENU_HINT": "选择 确定 长按关闭",
    "I18N_STATS_HINT_COMPACT": "选择 确定执行 长按返回",
    "I18N_PROFILE_HINT_COMPACT": "长按确定返回",
    "I18N_DIARY_HINT_COMPACT": "长按确定返回",
    "I18N_PET_HINT_COMPACT": "选择 确定切换 长按菜单",
    "I18N_ARMORY_HINT_COMPACT": "选择 确定操作 长按菜单",
    "I18N_ARCADE_HINT_COMPACT": "选择 确定开始 长按返回",
    "I18N_A_HATCH_COMPACT": "确定孵化",
    "I18N_CONFIRM_HINT_COMPACT": "选择 确定 长按返回",
    "I18N_EVENT_HINT_COMPACT": "选择 确定",
    "I18N_CONTINUE_COMPACT": "确定继续",
    "I18N_FILE_SHARE_HINT_COMPACT": "长按确定返回并关闭共享",
    "I18N_CLEAN_POOP_HINT_COMPACT": "确定清理便便 长按返回",
    "I18N_CHECKUP_READY_COMPACT": "确定复查",
    "I18N_BUY_EQUIP_COMPACT": "确定购买装备",
    "I18N_RESTART_HINT_COMPACT": "确定立即重启 超时自动",
    "I18N_GAME_JUMP_COMPACT": "确定跳跃",
    "I18N_GAME_EXIT_COMPACT": "长按确定菜单",
    "I18N_GAME_RETRY_COMPACT": "确定重来",
    "I18N_GUARD_COMPACT": "确定防御",
    "I18N_JUMP_HINT_COMPACT": "长按确定蓄力 松开跳跃",
    "I18N_PARKOUR_MAP_READY_COMPACT": "按确定出发",
    "I18N_PINBALL_LAUNCH_COMPACT": "按住确定 松开发射",
    "I18N_PINBALL_HINT_COMPACT": "左右挡板 确定双挡板",
    "I18N_FISH_TIMING_HINT_COMPACT": "光标到中间按确定",
    "I18N_TRAVEL_BACK_HINT_COMPACT": "长按确定菜单",
    "I18N_DIVINATION_MENU_HINT_COMPACT": "选择 确定进入 长按返回",
    "I18N_DIVINATION_BACK_MENU_COMPACT": "长按确定返回",
    "I18N_DIVINATION_A_DRAW_COMPACT": "确定摇签",
    "I18N_DIVINATION_A_TOSS_COMPACT": "确定投爻",
    "I18N_DIVINATION_A_REDRAW_COMPACT": "确定再摇一签",
    "I18N_DIVINATION_A_ROLL_COMPACT": "确定掷骰",
    "I18N_DIVINATION_DICE_REROLL_HINT_COMPACT": "3或18不计大小，按确定重掷",
    "I18N_FARM_BACK_HINT_COMPACT": "长按确定返回",
    "I18N_FARM_CONFIRM_HINT_COMPACT": "选择 确定 长按返回",
    "I18N_FARM_QUANTITY_HINT_COMPACT": "调整数量 确定制作 长按返回",
    "I18N_CLINIC_HINT_COMPACT": "确定用药 长按返回",
    "I18N_SOCIAL_HINT_COMPACT": "选择 确定 长按返回",
    "I18N_BREAKOUT_SERVE": "按确定发球",
    "I18N_BREAKOUT_FINISH_HINT": "按确定继续",
    "I18N_BREAKOUT_HINT_COMPACT": "左右移动 确定发球",
}


def width(s):
    w = 0
    for ch in s:
        w += 17 if ord(ch) >= 0x2E80 else 9
    return w - 1 if w else 0


def main():
    dry = "--dry" in sys.argv
    src = open(PATH, encoding="utf-8").read()
    cut = src.index("s_chinese")
    head, tail = src[:cut], src[cut:]
    missing, too_wide = [], []
    for key, new in MAP.items():
        pat = re.compile(r'(\[' + re.escape(key) + r'\]\s*=\s*)"((?:[^"\\]|\\.)*)"')
        m = pat.search(tail)
        if not m:
            missing.append(key)
            continue
        tail = tail[:m.start(2)] + new + tail[m.end(2):]
        w = width(new)
        if w > 236:
            too_wide.append((key, new, w))
    open(PATH, "w", encoding="utf-8", newline="\n").write(head + tail)

    print(f"改写 {len(MAP) - len(missing)} 条" + ("（dry 也照写，仅打印）" if dry else ""))
    if missing:
        print("未找到:", missing)
    if too_wide:
        print("超宽：")
        for k, v, w in too_wide:
            print(f"  {k:42s} {w:4d}px  {v}")
    else:
        print("全部 ≤236px")

    # 复查：中文表里还有没有 OK 残留 / 宽度超限
    tail = open(PATH, encoding="utf-8").read()
    z = tail[tail.index("s_chinese"):]
    left = [k for k, v in re.findall(r'\[(I18N_[A-Z0-9_]+)\]\s*=\s*"((?:[^"\\]|\\.)*)"', z) if "OK" in v]
    print("中文表残留 OK 条目：", left if left else "无")


if __name__ == "__main__":
    main()
