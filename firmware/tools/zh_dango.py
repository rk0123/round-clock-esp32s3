#!/usr/bin/env python3
"""把 dango 里未接 i18n 的英文界面文案替换成中文（专名保留）。

用法: python tools/zh_dango.py [--dry]
"""
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "src", "dango")

# (文件, [(英文, 中文, 期望次数)])  按顺序替换，长的先来
RULES = {
    "game_survivor.c": [
        ('"BOSS WAVE"', '"首领出现"', 1),
        ('"INCOMING %u"', '"%u 秒后"', 1),
        ('"BOTH ASLEEP HOLD OK"', '"双双入睡 长按确定"', 1),
        ('"BOTH ASLEEP  B EXIT"', '"双双入睡  B 退出"', 1),
        ('"WAITING TO WAKE"', '"等待醒来"', 2),
        ('"REVIVE %u/%u MEDKITS"', '"急救包 %u/%u"', 1),
        ('"MEDKIT +12 DEF"', '"急救 防+12"', 1),
        ('"PARTNER REVIVED"', '"团子复活"', 1),
        ('"PARTNER SLEEPING"', '"团子睡了"', 1),
        ('"PARTNER DOWN %u/%u"', '"团子倒下 %u/%u"', 1),
        ('"KNOCKBACK READY"', '"击退就绪"', 1),
        ('"WEAPON RESET L%u"', '"武器重置 L%u"', 1),
        ('"%s POWER UP"', '"%s 强化"', 1),
        ('"PET ASLEEP"', '"团子睡了"', 1),
        ('"PLAYER DOWN"', '"你倒下了"', 1),
        ('"NEXT WAVE"', '"下一波"', 1),
        ('"IN %u SECONDS"', '"%u 秒后"', 1),
        ('"ARRIVING"', '"马上开始"', 1),
        ('"HORDE CLEARED"', '"敌潮肃清"', 1),
        ('"DEFENSE BROKEN"', '"防线失守"', 1),
        ('"SCORE %lu  KILLS %lu"', '"得分 %lu 击杀 %lu"', 1),
        ('"HOLD OK EXIT"', '"长按确定退出"', 1),
        ('"A RESTART HOLD OK"', '"A 重来 长按确定"', 1),
        ('"B / MENU EXIT"', '"B / 菜单退出"', 1),
        ('"A RESTART  B EXIT"', '"A 重来  B 退出"', 1),
        ('"VICTORY"', '"胜利"', 1),
        ('"DEFEAT"', '"失败"', 1),
        ('"WAVE %u/%u"', '"波次 %u/%u"', 1),
        ('"BREACH %u"', '"失守 %u"', 1),
        ('"MAX %.1fs"', '"上限 %.1fs"', 1),
        ('"x%u COMBO"', '"%u 连击"', 1),
        ('"PUSH"', '"击退"', 1),
        ('"DOWN"', '"倒下"', 1),
        ('"SLEEP"', '"睡觉"', 1),
    ],
    "battle_ai.c": [
        ('"ATTACK", "SKILL", "ITEM", "GUARD", "ESCAPE",',
         '"攻击", "技能", "道具", "防御", "逃跑",', 1),
    ],
    "pet_pk.c": [
        ('"ATTACK", "GUARD", "CHARGE",', '"攻击", "防御", "蓄力",', 1),
    ],
    "ui_room.c": [
        ('"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT",',
         '"周日", "周一", "周二", "周三", "周四", "周五", "周六",', 1),
    ],
    "game_boss.c": [
        ('display_text(8, 36, "BOSS"', 'display_text(8, 36, "首领"', 1),
    ],
}


def main():
    dry = "--dry" in sys.argv
    ok = True
    for name, rules in RULES.items():
        path = os.path.join(SRC, name)
        body = open(path, encoding="utf-8").read()
        orig = body
        for en, zh, expect in rules:
            got = body.count(en)
            if got != expect:
                print("!! %s: %r 出现 %d 次（预期 %d）" % (name, en, got, expect))
                ok = False
                continue
            body = body.replace(en, zh)
        if body != orig and not dry:
            shutil.copy2(path, path + ".zhbak")
            open(path, "w", encoding="utf-8", newline="\n").write(body)
        print("%s %s" % ("DRY" if dry else "改", name))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
