#pragma once

#include <stdint.h>

/* 应用名称、固件版本和开发测试入口开关。 */
#define APP_NAME                "DANGO PET"
#define APP_VERSION             "1.9.104"

#if defined(DIGIPET_BOARD_DANGO_BOY)
#define APP_BOARD_DANGO_BOY     1
#define APP_COMPACT_INPUT       1
#define APP_HAS_EXTERNAL_SD     0
#define APP_FEATURE_RPG         0
#define APP_FEATURE_SECRET_GROVE 0
#define APP_FEATURE_GOMOKU      0
#define APP_FEATURE_MEMORY_GAME 0
#define APP_FEATURE_DIG_GAME    0
#define APP_FEATURE_SIMON       0
#else
#define APP_BOARD_DANGO_BOY     0
#define APP_COMPACT_INPUT       0
#define APP_HAS_EXTERNAL_SD     1
#define APP_FEATURE_RPG         1
#define APP_FEATURE_SECRET_GROVE 1
#define APP_FEATURE_GOMOKU      1
#define APP_FEATURE_MEMORY_GAME 1
#define APP_FEATURE_DIG_GAME    1
#define APP_FEATURE_SIMON       1
#endif
/* 设为 1 时开放训练、对战、跳跳乐等开发测试入口；正式固件保持 0。 */
#define APP_GAME_TEST_UNLOCK    0

/* 屏幕逻辑尺寸和刷新节拍；坐标系统始终使用 240x240。 */
#define DISPLAY_WIDTH           240
#define DISPLAY_HEIGHT          240
#define DISPLAY_TARGET_FPS      20
#define DISPLAY_FRAME_MS        (1000 / DISPLAY_TARGET_FPS)
/* Keep games at the stable display cadence used before the flappy update. */
#define GAME_DISPLAY_TARGET_FPS 20
#define GAME_DISPLAY_FRAME_MS   (1000 / GAME_DISPLAY_TARGET_FPS)
/* Preserve the pre-6849 game motion feel without overcounting every frame. */
#define GAME_MOTION_TIME_PERCENT 200u

/* 自动存档、息屏和游戏流程时间，单位均为秒或毫秒。 */
/* 每隔 5 分钟执行一次完整自动存档。 */
#define PET_AUTOSAVE_SECONDS    300
/* 高频状态变化后的合并保存延迟，避免重复写 NVS。 */
#define PET_SAVE_DEBOUNCE_MS    1500
/* 30 秒无操作后降低背光，但不会让宠物自动睡觉。 */
#define IDLE_DIM_AFTER_MS       30000u
/* 自动变暗时使用正常背光的 25%。 */
#define IDLE_DIM_PERCENT        25u
/* 小游戏开始前的倒计时和结算后的防误触锁。 */
#define GAME_START_COUNTDOWN_MS  3000u
/* SD 快照恢复成功后的自动重启等待时间。 */
#define RESTORE_RESTART_DELAY_MS 5000u
/* 宠物能量低于/高于这两个阈值时自动入睡或自然醒。 */
#define PET_AUTO_SLEEP_ENERGY   180u
#define PET_AUTO_WAKE_ENERGY    760u
/* A hungry pet must eat before it can begin manual or automatic sleep. */
#define PET_SLEEP_MIN_HUNGER    220u
/* A dirty pet is cleaned before sleep; two or more poop piles also block sleep. */
#define PET_SLEEP_MIN_HYGIENE   180u
#define PET_SLEEP_MAX_POOPS     1u
#define PET_HAPPINESS_RECOVERY_SLEEP_PER_MINUTE 4u
#define PET_HAPPINESS_DECAY_AWAKE_PER_MINUTE 4u
#define PET_HAPPINESS_RECOVERY_COMFORT_PER_MINUTE 2u
#define PET_HAPPINESS_COMFORT_MIN 500u
/* 日常衰减按每日约三餐、一至两次清洁设计；夜间作息减缓基础需求衰减。 */
#define PET_HUNGER_DECAY_AWAKE_PER_MINUTE   1u
#define PET_HYGIENE_DECAY_AWAKE_PER_MINUTE  1u
#define PET_HUNGER_DECAY_SLEEP_PER_MINUTE   1u
#define PET_HYGIENE_DECAY_SLEEP_PER_MINUTE  1u
/* 夜间睡眠仍缓慢消耗，但比白天慢：按 1/divisor 的有效时间折算衰减量。
   清洁比饥饿下降更慢（除数更大），使晨起饥饿感强于清洁需求。 */
#define PET_HUNGER_NIGHT_DECAY_DIVISOR      2u
#define PET_HYGIENE_NIGHT_DECAY_DIVISOR     3u
#define PET_TRAVEL_MIN_ENERGY               120u
#define PET_TRAVEL_START_ENERGY_COST         60u
#define PET_HUNGER_DECAY_TRAVEL_PER_MINUTE  3u
#define PET_ENERGY_DECAY_TRAVEL_PER_MINUTE  4u
#define PET_HYGIENE_DECAY_TRAVEL_PER_MINUTE 3u
#define PET_HAPPINESS_RECOVERY_TRAVEL_PER_MINUTE 4u
#define PET_TRAVEL_RETURN_ENERGY            30u
#define PET_TRAVEL_ENERGY_DRINK_RETURN_ENERGY 60u
/* 当前想吃食物的稳定窗口；窗口内只允许需求跨阈值时切换分类。 */
#define PET_FOOD_CRAVING_SECONDS (30u * 60u)
/* 手动睡眠至少持续 2 分钟；起床气最长持续 70 秒。 */
#define PET_MANUAL_SLEEP_MIN_MS (2u * 60u * 1000u)
/* 手动唤醒后暂缓低精力自动入睡，留出喂食和照料操作时间。 */
#define PET_MANUAL_WAKE_HOLD_MS (2u * 60u * 1000u)
/* 主页摸头成功后的冷却时间，避免连续按键无限增加状态。 */
#define PET_HOME_PET_COOLDOWN_MS 2000u
#define PET_WAKE_GRUMPY_MS      70000u
/*
 * 玄学馆无限模式：
 * 0：抽签、六爻每天各一次，结果与时间高水位写入 NVS/SD 快照。
 * 1：两种玩法可重复求取，结果仅保存在本次运行内存，不写持久化存储。
 */
#ifndef DIVINATION_UNLIMITED_MODE_ENABLED
#define DIVINATION_UNLIMITED_MODE_ENABLED 0
#endif
/* 编译期开关：启用旅行页 START 手动结束当前旅行。 */
#ifndef TRAVEL_MANUAL_END_BUTTON_ENABLED
#define TRAVEL_MANUAL_END_BUTTON_ENABLED 0
#endif
/* 深度休眠维护唤醒周期；维护流程不初始化屏幕和音频。 */
#define POWER_MAINTENANCE_WAKE_SECONDS (5u * 60u)
/* 小游戏能量消耗按结算结果折算，金币奖励再按比例并设上限。 */
#define GAME_SETTLEMENT_ENERGY_PERCENT 30u
#define GAME_COIN_REWARD_PERCENT 30u
#define GAME_COIN_REWARD_CAP 60u
/* 电量按 20%/10%/5% 三档递减提醒，充电回升到 25% 后重新布防。 */
#define BATTERY_ALERT_LOW_PERCENT      20u
#define BATTERY_ALERT_CRITICAL_PERCENT 10u
#define BATTERY_ALERT_FINAL_PERCENT     5u
#define BATTERY_ALERT_RESET_PERCENT    25u
/* Dango Boy 累计三次低电量提醒后关机；第三次提示保留数秒以便玩家看到。 */
#define BATTERY_SHUTDOWN_WARNING_LIMIT  3u
#define BATTERY_SHUTDOWN_DELAY_MS       4500u
/* Dango Boy 的 PWREN 必须持续输出高电平 6 秒，电源锁存电路才会断电。 */
#define POWER_OFF_HOLD_MS               6000u
/* 世界 Boss 独立金币上限，避免高奖励玩法破坏经济平衡。 */
#define WORLD_BOSS_WIN_COIN_CAP 22u
#define WORLD_BOSS_LOSS_COIN_CAP 6u

/* NVS 存档魔数和版本；修改结构布局时必须同步升级对应版本。 */
#define PET_STATE_MAGIC         0x50455431u
#define PET_ROSTER_MAGIC        0x524F5354u
#define WORK_STATE_MAGIC        0x574F524Bu
#define APP_SETTINGS_MAGIC      0x53455431u
#define PET_STATE_VERSION       10
#define PET_ROSTER_VERSION      3
#define WORK_STATE_VERSION      3
#define APP_SETTINGS_VERSION    3
/* 最多保存 5 只宠物，所有并行分表均使用这个槽位数量。 */
#define PET_ROSTER_MAX          5

/* 孵化、新生安静期和后续年龄门槛，单位为秒。 */
#define PET_EGG_SECONDS         (2u * 60u)
#define PET_NEWBORN_QUIET_SECONDS (10u * 60u)
#define PET_BABY_SECONDS        (60u * 60u)
#define PET_CHILD_SECONDS       (24u * 60u * 60u)
#define PET_TEEN_SECONDS        (72u * 60u * 60u)

/* 状态值统一范围；性格轴为 -1000 到 +1000。 */
#define PET_STAT_MAX            1000u
#define PET_PERSONALITY_SCORE_MAX 1000
/* 复查要求以及治疗、住院、出院虚弱期的时间阈值。 */
#define PET_DISEASE_CHECKUP_HEALTH 450u
#define PET_DISEASE_CHECKUP_CARE_MIN 300u
#define PET_DISEASE_REVIEW_SECONDS        300u
#define PET_DISEASE_HOSPITAL_SECONDS      (4u * 60u * 60u)
#define PET_DISEASE_HOSPITAL_STAY_SECONDS 600u
#define PET_DISEASE_POST_HOSPITAL_SECONDS 300u
#define PET_FRAILTY_SECONDS               600u
/* 疾病总触发线：任一条件达到后进入疾病判定。 */
#define PET_DISEASE_TRIGGER_HEALTH         160u
#define PET_DISEASE_TRIGGER_POOPS          4u
#define PET_DISEASE_TRIGGER_HYGIENE        70u
#define PET_DISEASE_TRIGGER_MISTAKES       3u
/* 关键状态需持续恶化一段时间才会生病，避免短暂低落立即住院。 */
#define PET_DISEASE_RISK_SECONDS           1800u
#define PET_CARE_MISTAKE_INTERVAL_SECONDS   600u
#define PET_DISEASE_ACTIVE_HEALTH_LOSS_PER_MINUTE 2u
#define PET_URGENT_HEALTH_LOSS_PER_MINUTE    2u
/* 痊愈后的免疫窗口，以及多次住院触发退化所需的累计次数。 */
#define PET_DISEASE_COOLDOWN_SECONDS       (6u * 60u * 60u)
#define PET_MULTI_HOSPITAL_SETBACK_COUNT    3u

/* 清醒状态下的自然排便间隔与堆积上限，按成长阶段调整。 */
/* Keep one to three baseline events visible during a normal waking day. */
#define PET_POOP_INTERVAL_BABY_SECONDS     (4u * 60u * 60u)
#define PET_POOP_INTERVAL_CHILD_SECONDS    (5u * 60u * 60u)
#define PET_POOP_INTERVAL_TEEN_SECONDS     (6u * 60u * 60u)
#define PET_POOP_INTERVAL_ADULT_SECONDS    (8u * 60u * 60u)
/* Each hunger point restored advances digestion by four seconds. */
#define PET_POOP_DIGESTION_SECONDS_PER_HUNGER 4u
#define PET_POOP_MAX_COUNT                  4u
#define PET_POOP_URGENT_COUNT               3u
/* 长时间离线补算时先提供基础照料保护，避免一次补算直接判病。 */
#define PET_OFFLINE_CATCHUP_SECONDS         600u
#define PET_OFFLINE_HUNGER_FLOOR            180u
#define PET_OFFLINE_HYGIENE_FLOOR           180u
#define PET_OFFLINE_HEALTH_FLOOR            200u

typedef enum {
    APP_LANGUAGE_EN = 0,
    APP_LANGUAGE_ZH = 1,
} app_language_t;
