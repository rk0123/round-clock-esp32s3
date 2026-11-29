#pragma once
// ============================================================
//  团子精灵（Dango Pet）· 圆屏移植版 v3.3
//  上游：https://gitee.com/weixiaoyixiahaha/digipet_-esp32
//        团子精灵 DANGO PET v1.9.104（ESP-IDF 5.3 / 240x240 ST7789 方屏 / 三实体键）
//
//  移植范围 = **养成内核 + 主页表现**：
//    · 七项数值、五阶段成长、便便、疾病与治疗、昼夜睡眠 —— 数值与判据逐条对齐
//      上游 main/core/pet.c 与 main/include/app_config.h，改动都在注释里标了「上游」
//    · **不搬** 上游 24MB 的 generated_sprites.c（16MB Flash 装不下，且 app 分区已用
//      2.65MB），团子改成本文件里运行时自绘 —— 团子本来就是圆球，圆屏反而更合适
//    · **不搬** 职业 / 商店 / 旅行 / RPG / 17 个小游戏 / 星轨玄学馆（那些是独立玩法模块，
//      逐个移植要重写 main/app/*.c 的控制器；这一版先把「养得住」做扎实）
//    · 交互从「三实体键（左右 + OK）」改为「触摸圆键 + 点团子」，方屏 240 的版式
//      改为圆屏 360 安全区 r≤158 的三键 + 双辅键布局
//
//  存 NVS rcfg/petdan（一条 blob，约 70B）。老固件的 Buddy 数据（rcfg/wb.*）不动。
// ============================================================

// ------------------------------------------------------------ 数值常量（对齐上游 app_config.h）
#define DG_STAT_MAX        1000     // 上游 PET_STAT_MAX
#define DG_EGG_SECONDS     (2u * 60u)          // 蛋 2 分钟自然孵化
#define DG_BABY_SECONDS    (60u * 60u)         // 上游 PET_BABY_SECONDS：1 小时进软团
#define DG_CHILD_SECONDS   (24u * 60u * 60u)   // 24 小时进星团
#define DG_TEEN_SECONDS    (72u * 60u * 60u)   // 72 小时进团子王
#define DG_HUNGER_AWAKE    1        // 清醒时 饥饿 -1/分钟
#define DG_HAPPY_AWAKE     4        // 清醒时 开心 -4/分钟（上游最大消耗，属正常）
#define DG_ENERGY_AWAKE    8        // 清醒时 精力 -8/分钟
#define DG_HYGIENE_AWAKE   1
#define DG_ENERGY_SLEEP    80       // 睡眠 精力 +80/分钟
#define DG_HAPPY_SLEEP     4        // 睡眠 开心 +4/分钟（需安睡条件）
#define DG_HAPPY_COMFORT   2        // 三项都 >=500 且不病不虚 时 开心 +2/分钟
#define DG_COMFORT_MIN     500
#define DG_SLEEP_MIN_HUNGER  220
#define DG_SLEEP_MIN_HYGIENE 180
#define DG_SLEEP_MAX_POOPS   1
#define DG_POOP_MAX          4
#define DG_POOP_URGENT       3
#define DG_CARE_MISTAKE_INTERVAL 600   // 每 10 分钟"需要照料却没管"记一次失误
#define DG_DISEASE_TRIGGER_HEALTH   160
#define DG_DISEASE_TRIGGER_HYGIENE  70
#define DG_DISEASE_TRIGGER_MISTAKES 3
#define DG_DISEASE_RISK_SECONDS     1800   // 关键状态要持续 30 分钟才生病
#define DG_DISEASE_ACTIVE_LOSS      2      // 病中 健康 -2/分钟
#define DG_DISEASE_TREAT_SECONDS    300    // 吃药后等 5 分钟复查
#define DG_HOSPITAL_SECONDS         600    // 住院 10 分钟（上游 4 小时，演示性取舍）
#define DG_OFFLINE_CATCHUP          600
#define DG_OFFLINE_HUNGER_FLOOR     180
#define DG_OFFLINE_HYGIENE_FLOOR    180
#define DG_OFFLINE_HEALTH_FLOOR     200

// 阶段
enum : uint8_t { DG_STAGE_EGG = 0, DG_STAGE_BABY, DG_STAGE_CHILD, DG_STAGE_TEEN, DG_STAGE_ADULT, DG_STAGE_N };
enum : uint8_t { DG_PATH_BALANCED = 0, DG_PATH_CARING, DG_PATH_BATTLE };
enum : uint8_t { DG_DIS_NONE = 0, DG_DIS_COLD, DG_DIS_STOMACH, DG_DIS_FEVER, DG_DIS_N };
enum : uint8_t { DG_PHASE_NONE = 0, DG_PHASE_ACTIVE, DG_PHASE_TREATING, DG_PHASE_HOSPITAL };

static const char *const DG_STAGE_CN[DG_STAGE_N] = {
  "团子蛋", "白团子", "软团子", "星团子", "团子王"
};
static const char *const DG_PATH_CN[3] = { "平衡", "温柔", "战斗" };
static const char *const DG_DIS_CN[DG_DIS_N] = { "健康", "感冒", "肠胃炎", "发烧" };
// 症状描述：不直接告诉玩家病名，让他按描述选药 —— 上游就是这么设计的
static const char *const DG_DIS_SYMPTOM[DG_DIS_N] = {
  "", "打喷嚏 / 鼻子发凉", "肚子咕咕叫 / 不想吃", "脸颊发烫 / 没力气"
};

// ------------------------------------------------------------ 状态
struct DangoState {
  uint32_t magic;      // 'DNG1' 校验，读坏了直接重养，不带着脏数据跑
  uint16_t ver;
  uint8_t  stage, path;
  bool     asleep, sick;
  uint16_t hunger, happiness, energy, hygiene, health, discipline, strength;
  uint32_t age;        // 秒
  uint16_t weight;
  uint16_t careScore, careMistakes;
  uint16_t poops, poopTimer, neglect;
  uint16_t hatch;
  uint8_t  dis, phase, failedTreat;
  uint16_t diseaseSec, treatSec, riskSec;
  uint32_t lastEpoch;  // 上次存档的墙钟（离线追赶用）
};
static DangoState  dg;
static uint32_t    dgLastMs = 0;
static uint32_t    dgSaveMs = 0;
static uint8_t     dgPage   = 0;      // 0 主页 / 1 详情
static uint32_t    dgFxMs   = 0;      // 互动特效结束时刻
static uint8_t     dgFxKind = 0;      // 1 爱心 / 2 泡泡 / 3 食物
static char        dgToast[40] = {0};
static uint32_t    dgToastUntil = 0;
static uint32_t    dgAnimMs = 0;      // 帧动画基准（呼吸/眨眼）
static bool        dgDirty = true;

#define DG_MAGIC 0x31474E44u   // 'DNG1' 小端

static uint16_t dgClamp(int v, int max = DG_STAT_MAX) {
  if (v < 0) return 0;
  return v > max ? (uint16_t)max : (uint16_t)v;
}
static void dgSay(const char *s) {
  snprintf(dgToast, sizeof(dgToast), "%s", s);
  dgToastUntil = millis() + 1800;
}

// ------------------------------------------------------------ 存档
static void dgSave() {
  dg.lastEpoch = (uint32_t)time(nullptr);
  Preferences p;
  if (!p.begin("rcfg", false)) return;
  p.putBytes("petdan", &dg, sizeof(dg));
  p.end();
  dgSaveMs = millis();
  dgDirty = false;
}
static void dgReset(bool keepPath = false) {
  uint8_t path = keepPath ? dg.path : DG_PATH_BALANCED;
  memset(&dg, 0, sizeof(dg));
  dg.magic = DG_MAGIC;
  dg.ver = 1;
  dg.path = path;
  // 初始值与上游 pet_state_default() 一致
  dg.hunger = 650; dg.happiness = 650; dg.energy = 800;
  dg.hygiene = 850; dg.health = DG_STAT_MAX;
  dg.discipline = 300; dg.strength = 120;
  dg.weight = 5;
  dg.lastEpoch = (uint32_t)time(nullptr);
  dgSave();
}

// ------------------------------------------------------------ 规则内核（对齐上游 pet.c）
static uint32_t dgPoopInterval(uint8_t stage) {
  switch (stage) {
    case DG_STAGE_BABY:  return 4u * 3600u;
    case DG_STAGE_CHILD: return 5u * 3600u;
    case DG_STAGE_TEEN:  return 6u * 3600u;
    default:             return 8u * 3600u;
  }
}
static uint8_t dgStageForAge(uint32_t age) {
  if (age >= DG_TEEN_SECONDS)  return DG_STAGE_ADULT;
  if (age >= DG_CHILD_SECONDS) return DG_STAGE_TEEN;
  if (age >= DG_BABY_SECONDS)  return DG_STAGE_CHILD;
  if (age >= DG_EGG_SECONDS)   return DG_STAGE_BABY;
  return DG_STAGE_EGG;
}
static void dgChoosePath() {
  if (dg.path != DG_PATH_BALANCED) return;
  if (dg.strength >= 550)                                dg.path = DG_PATH_BATTLE;
  else if (dg.careScore >= 450 && dg.careMistakes <= 2)   dg.path = DG_PATH_CARING;
}
// 按症状/卫生/饥饿/健康/失误加权抽病型（上游 disease_for_pet 的简化版：
// 去掉天气与职业修正，权重比例保持一致）
static uint8_t dgRollDisease() {
  int wCold = 30 + (DG_STAT_MAX - dg.hygiene) / 25 + dg.careMistakes * 4;
  int wStomach = 20 + (DG_STAT_MAX - dg.hunger) / 30 + dg.poops * 12;
  int wFever = 10 + (DG_STAT_MAX - dg.health) / 20 + (DG_STAT_MAX - dg.energy) / 40;
  int total = wCold + wStomach + wFever;
  if (total <= 0) return DG_DIS_COLD;
  int r = (int)(random(total));
  if (r < wCold) return DG_DIS_COLD;
  if (r < wCold + wStomach) return DG_DIS_STOMACH;
  return DG_DIS_FEVER;
}
static void dgBeginDisease() {
  dg.sick = true;
  dg.dis = dgRollDisease();
  dg.phase = DG_PHASE_ACTIVE;
  dg.diseaseSec = 0; dg.treatSec = 0; dg.failedTreat = 0;
  dgSay("团子生病了");
  dgFxKind = 0;
}
static void dgCure() {
  dg.sick = false; dg.dis = DG_DIS_NONE; dg.phase = DG_PHASE_NONE;
  dg.diseaseSec = 0; dg.treatSec = 0; dg.riskSec = 0;
  dgSay("治好啦");
  dgFxKind = 1; dgFxMs = millis() + 1600;
}
// 住院：上游是"误诊 2 次 / 累计 3 次出院时退一阶"。这里保留退阶，住院时长压到 10 分钟
// （演示设备不会真的挂着 4 小时等床位）。
static void dgHospitalize() {
  dg.phase = DG_PHASE_HOSPITAL;
  dg.treatSec = 0;
  dg.health = dgClamp((int)dg.health + 260);
  dgSay("转去住院了");
}
static void dgDischarge() {
  if (dg.stage == DG_STAGE_ADULT)      { dg.stage = DG_STAGE_TEEN;  dg.age = DG_CHILD_SECONDS; }
  else if (dg.stage == DG_STAGE_TEEN)  { dg.stage = DG_STAGE_CHILD; dg.age = DG_BABY_SECONDS; }
  else if (dg.stage == DG_STAGE_CHILD) { dg.stage = DG_STAGE_BABY;  dg.age = DG_EGG_SECONDS; }
  dg.sick = false; dg.dis = DG_DIS_NONE; dg.phase = DG_PHASE_NONE;
  dg.diseaseSec = 0; dg.treatSec = 0; dg.riskSec = 0;
  dg.health = dgClamp((int)dg.health + 300);
  dg.hygiene = DG_STAT_MAX;
  dg.poops = 0;
  dgSay("出院了 状态回退一阶");
}

// 时间推进。所有衰减都按「秒」直接算，避免逐帧累加丢精度。
// 上游是按 age 前后差值算的（rate_delta），效果一样但更耐得住长时间跳变。
static void dgApplyElapsed(uint32_t sec) {
  if (sec == 0) return;
  const uint32_t before = dg.age;
  dg.age += sec;

  if (dg.stage == DG_STAGE_EGG) {
    uint64_t prog = (uint64_t)dg.age * DG_STAT_MAX / DG_EGG_SECONDS;
    dg.hatch = prog > DG_STAT_MAX ? DG_STAT_MAX : (uint16_t)prog;
  } else if (dg.asleep) {
    dg.energy = dgClamp((int)dg.energy + (int)(sec * DG_ENERGY_SLEEP / 60));
    dg.hunger = dgClamp((int)dg.hunger - (int)(sec * DG_HUNGER_AWAKE / 60));
    dg.hygiene = dgClamp((int)dg.hygiene - (int)(sec * DG_HYGIENE_AWAKE / 60));
    bool restful = !dg.sick && dg.hunger >= DG_SLEEP_MIN_HUNGER &&
                   dg.hygiene >= DG_SLEEP_MIN_HYGIENE && dg.poops <= DG_SLEEP_MAX_POOPS;
    if (restful) dg.happiness = dgClamp((int)dg.happiness + (int)(sec * DG_HAPPY_SLEEP / 60));
  } else {
    dg.hunger    = dgClamp((int)dg.hunger    - (int)(sec * DG_HUNGER_AWAKE / 60));
    dg.happiness = dgClamp((int)dg.happiness - (int)(sec * DG_HAPPY_AWAKE / 60));
    dg.energy    = dgClamp((int)dg.energy    - (int)(sec * DG_ENERGY_AWAKE / 60));
    dg.hygiene   = dgClamp((int)dg.hygiene   - (int)(sec * DG_HYGIENE_AWAKE / 60));
    // 三项都在舒适线以上、没病没虚弱 → 开心缓慢回血（上游"自主满足"）
    if (!dg.sick && dg.hunger >= DG_COMFORT_MIN &&
        dg.hygiene >= DG_COMFORT_MIN && dg.health >= DG_COMFORT_MIN) {
      dg.happiness = dgClamp((int)dg.happiness + (int)(sec * DG_HAPPY_COMFORT / 60));
    }
    // 离线追赶时给三项地板，别让"关了机一夜"直接把宠物逼到生病线以下
    if (sec >= DG_OFFLINE_CATCHUP && !dg.sick) {
      if (dg.hunger  < DG_OFFLINE_HUNGER_FLOOR)  dg.hunger  = DG_OFFLINE_HUNGER_FLOOR;
      if (dg.hygiene < DG_OFFLINE_HYGIENE_FLOOR) dg.hygiene = DG_OFFLINE_HYGIENE_FLOOR;
      if (dg.health  < DG_OFFLINE_HEALTH_FLOOR)  dg.health  = DG_OFFLINE_HEALTH_FLOOR;
    }
    // 便便：累计时间跨过阶段间隔就 +1 份，最多 4 份
    if (dg.stage != DG_STAGE_EGG && dg.poops < DG_POOP_MAX) {
      uint32_t interval = dgPoopInterval(dg.stage);
      uint32_t t = (uint32_t)dg.poopTimer + sec;
      while (t >= interval && dg.poops < DG_POOP_MAX) { t -= interval; dg.poops++; }
      dg.poopTimer = (uint16_t)(t > 65535 ? 65535 : t);
    }
  }

  // ---- 疾病 ----
  if (dg.sick) {
    dg.diseaseSec = (uint16_t)(dg.diseaseSec + sec > 65535 ? 65535 : dg.diseaseSec + sec);
    dg.health = dgClamp((int)dg.health - (int)(sec * DG_DISEASE_ACTIVE_LOSS / 60));
    if (dg.phase == DG_PHASE_TREATING) {
      dg.treatSec = (uint16_t)(dg.treatSec + sec > 65535 ? 65535 : dg.treatSec + sec);
      if (dg.treatSec >= DG_DISEASE_TREAT_SECONDS) {
        dgCure();                       // 药对路：5 分钟后复查痊愈
      }
    } else if (dg.phase == DG_PHASE_HOSPITAL) {
      dg.treatSec = (uint16_t)(dg.treatSec + sec > 65535 ? 65535 : dg.treatSec + sec);
      if (dg.treatSec >= DG_HOSPITAL_SECONDS) dgDischarge();
    } else if (dg.hygiene < DG_DISEASE_TRIGGER_HYGIENE && dg.health < 120) {
      // 既脏又虚，扛不住 → 直接送医（上游也是这条兜底）
      dgHospitalize();
    }
  } else if (dg.stage != DG_STAGE_EGG) {
    // 持续风险判据：健康 <160 / 便便 4 份 / (卫生 <70 且 失误 >=3)，且维持 30 分钟才发作
    bool trigger = dg.health < DG_DISEASE_TRIGGER_HEALTH ||
                   dg.poops >= DG_POOP_MAX ||
                   (dg.hygiene < DG_DISEASE_TRIGGER_HYGIENE &&
                    dg.careMistakes >= DG_DISEASE_TRIGGER_MISTAKES);
    if (trigger) {
      dg.riskSec += sec;
      if (dg.riskSec >= DG_DISEASE_RISK_SECONDS) { dg.riskSec = 0; dgBeginDisease(); }
    } else {
      dg.riskSec = 0;
    }
  }
  // 需要照料却没管：每 10 分钟记一次失误（上游 neglect_seconds / 600）
  bool urgent = dg.hunger < 100 || dg.hygiene < 120 ||
                dg.poops >= DG_POOP_URGENT || dg.health < DG_DISEASE_TRIGGER_HEALTH;
  if (!dg.asleep && urgent && dg.phase != DG_PHASE_HOSPITAL) {
    dg.neglect = (uint16_t)(dg.neglect + sec > 65535 ? 65535 : dg.neglect + sec);
    uint16_t m = (uint16_t)(dg.neglect / DG_CARE_MISTAKE_INTERVAL);
    if (m > dg.careMistakes) dg.careMistakes = m;
  } else if (!urgent) {
    dg.neglect = 0;
  }

  // ---- 成长 ----
  uint8_t st = dgStageForAge(dg.age);
  if (st > dg.stage) {
    dg.stage = st;
    if (st == DG_STAGE_BABY) { dgSay("孵化啦"); dgFxKind = 1; dgFxMs = millis() + 1800; }
    else if (st == DG_STAGE_ADULT) { dgSay("长成团子王"); dgFxKind = 1; dgFxMs = millis() + 1800; }
    else { dgSay("进化了"); dgFxKind = 1; dgFxMs = millis() + 1500; }
  }
  if (dg.stage >= DG_STAGE_TEEN) dgChoosePath();
  (void)before;
}

// 主循环里每秒推一次
static void dgTick() {
  uint32_t now = millis();
  if (dgLastMs == 0) { dgLastMs = now; return; }
  uint32_t dt = now - dgLastMs;
  if (dt < 1000) return;
  dgLastMs = now;
  if (dt > 60000) dt = 1000;      // 主循环卡了（TLS/音频），只记 1s，剩下靠墙钟补
  dgApplyElapsed(dt / 1000);
  dgDirty = true;
  if (now - dgSaveMs > 60000) dgSave();
}

// ------------------------------------------------------------ 动作
static void dgFeed() {
  if (dg.phase == DG_PHASE_HOSPITAL) { dgSay("在住院"); return; }
  if (dg.asleep) { dgSay("先叫醒它"); return; }
  if (dg.stage == DG_STAGE_EGG) { dgSay("蛋还吃不了"); return; }
  if (dg.hunger >= 950) { dgSay("吃不下了"); return; }
  uint16_t before = dg.hunger;
  dg.hunger    = dgClamp((int)dg.hunger + 300);
  dg.happiness = dgClamp((int)dg.happiness + 35);
  dg.health    = dgClamp((int)dg.health + 10);
  dg.energy    = dgClamp((int)dg.energy + 40);
  dg.weight    = dgClamp((int)dg.weight + 1, 999);
  // 吃进去的量会推进消化计时：吃得越多排便越早（上游 pet_note_food_consumed）
  uint16_t gained = dg.hunger > before ? (uint16_t)(dg.hunger - before) : 0;
  if (gained && dg.stage != DG_STAGE_EGG) {
    uint32_t interval = dgPoopInterval(dg.stage);
    uint32_t pressure = (uint32_t)gained * 4u;
    uint32_t t = (uint32_t)dg.poopTimer + pressure;
    if (t > interval - 1) t = interval - 1;
    dg.poopTimer = (uint16_t)t;
  }
  dg.careScore = dgClamp((int)dg.careScore + 6);
  dgSay("吃得好饱");
  dgFxKind = 3; dgFxMs = millis() + 1200;
}
static void dgClean() {
  if (dg.phase == DG_PHASE_HOSPITAL) { dgSay("在住院"); return; }
  if (dg.stage == DG_STAGE_EGG) { dgSay("蛋不用洗"); return; }
  if (dg.asleep) { dgSay("先叫醒它"); return; }
  if (dg.hygiene >= 980 && dg.poops == 0) { dgSay("已经很干净"); return; }
  bool hadPoop = dg.poops > 0;          // 先记下来：下面清零后就没法判断了
  dg.hygiene = DG_STAT_MAX;
  dg.poops = 0; dg.poopTimer = 0; dg.neglect = 0;
  dg.happiness = dgClamp((int)dg.happiness + 25);
  dg.health    = dgClamp((int)dg.health + 70);
  dg.careScore = dgClamp((int)dg.careScore + 10);
  dgSay(hadPoop ? "扫干净啦" : "洗得香喷喷");
  dgFxKind = 2; dgFxMs = millis() + 1400;
}
static void dgPet() {
  if (dg.phase == DG_PHASE_HOSPITAL) { dgSay("在住院"); return; }
  if (dg.asleep) { dgSay("睡得很香"); return; }
  if (dg.stage == DG_STAGE_EGG) {
    dg.hatch = dgClamp((int)dg.hatch + 140);
    dg.happiness = dgClamp((int)dg.happiness + 20);
    if (dg.hatch >= DG_STAT_MAX) { dg.age = DG_EGG_SECONDS; dg.stage = DG_STAGE_BABY; dgSay("孵化啦"); }
    else dgSay("蛋在动");
  } else {
    dg.happiness = dgClamp((int)dg.happiness + 90);
    dg.careScore = dgClamp((int)dg.careScore + 8);
    dgSay("好开心");
  }
  dgFxKind = 1; dgFxMs = millis() + 1200;
}
static void dgToggleSleep() {
  if (dg.phase == DG_PHASE_HOSPITAL) { dgSay("在住院"); return; }
  if (dg.stage == DG_STAGE_EGG) { dgSay("蛋还在孵"); return; }
  if (!dg.asleep) {
    if (dg.hunger < DG_SLEEP_MIN_HUNGER)  { dgSay("太饿了 先喂点"); return; }
    if (dg.hygiene < DG_SLEEP_MIN_HYGIENE || dg.poops > DG_SLEEP_MAX_POOPS) {
      dgSay("先清洁一下"); return;
    }
    dg.asleep = true; dgSay("睡着了");
  } else {
    dg.asleep = false; dgSay("醒啦");
  }
}
// 治疗：三选一，选对才治得好。上游是「诊断 -> 选药 -> 等待 -> 复查」，这里保留选药与等待，
// 把「诊断」换成症状描述（屏上直接读），因为圆屏上没有足够的按钮位置再开一页诊所。
static void dgTreat(uint8_t medicine) {
  if (!dg.sick) { dgSay("它没生病"); return; }
  if (dg.phase == DG_PHASE_HOSPITAL) { dgSay("医生在管"); return; }
  if (dg.phase == DG_PHASE_TREATING) { dgSay("药效还没上来"); return; }
  if (medicine == (uint8_t)dg.dis) {
    dg.phase = DG_PHASE_TREATING;
    dg.treatSec = 0;
    dgSay("吃对药了 等一会");
  } else {
    dg.failedTreat++;
    dg.health = dgClamp((int)dg.health - 40);
    dg.happiness = dgClamp((int)dg.happiness - 30);
    dgSay("吃错药了 更难受");
    if (dg.failedTreat >= 2) dgHospitalize();
  }
}

// 渲染与交互见 pet_ui.h（1:1 使用上游像素素材）

// ============================================================
//  串口命令 + 初始化
//  DANGO / DANGOFEED / DANGOCLEAN / DANGOPET / DANGOSLEEP
//  DANGOSTAGE <0..4> / DANGOSICK <0..3> / DANGOCURE / DANGORESET
// ============================================================
static void dgCmd(const String &cmd) {
  if (cmd == "DANGO" || cmd == "PETDANGO") {
    Serial.printf("[DG] stage=%s path=%s age=%lus H%d P%d E%d C%d HP%d D%d S%d\n",
                  DG_STAGE_CN[dg.stage], DG_PATH_CN[dg.path], (unsigned long)dg.age,
                  dg.hunger, dg.happiness, dg.energy, dg.hygiene, dg.health,
                  dg.discipline, dg.strength);
    Serial.printf("[DG] asleep=%d sick=%d(%s phase=%d) poops=%d weight=%d care=%d mis=%d risk=%us\n",
                  (int)dg.asleep, (int)dg.sick, DG_DIS_CN[dg.dis], (int)dg.phase,
                  dg.poops, dg.weight, dg.careScore, dg.careMistakes, (unsigned)dg.riskSec);
    return;
  }
  if (cmd == "DANGOFEED")  { dgFeed();  dgSave(); render(); return; }
  if (cmd == "DANGOCLEAN") { dgClean(); dgSave(); render(); return; }
  if (cmd == "DANGOPET")   { dgPet();   dgSave(); render(); return; }
  if (cmd == "DANGOSLEEP") { dgToggleSleep(); dgSave(); render(); return; }
  if (cmd.startsWith("DANGOSTAGE ")) {
    int s = cmd.substring(11).toInt();
    if (s < 0 || s >= DG_STAGE_N) { Serial.println("[DG] stage out of range"); return; }
    dg.stage = (uint8_t)s;
    dg.age = (s == DG_STAGE_EGG) ? 0 : (s == DG_STAGE_BABY) ? DG_EGG_SECONDS :
             (s == DG_STAGE_CHILD) ? DG_BABY_SECONDS : (s == DG_STAGE_TEEN) ?
             DG_CHILD_SECONDS : DG_TEEN_SECONDS;
    dg.hatch = DG_STAT_MAX;
    dgSave(); render();
    Serial.printf("[DG] stage forced -> %s\n", DG_STAGE_CN[dg.stage]);
    return;
  }
  if (cmd.startsWith("DANGOSICK ")) {
    int d = cmd.substring(10).toInt();
    if (d <= 0 || d >= DG_DIS_N) { dg.sick = false; dg.dis = 0; dg.phase = 0; }
    else { dg.sick = true; dg.dis = (uint8_t)d; dg.phase = DG_PHASE_ACTIVE; dg.diseaseSec = 0; }
    dgSave(); render();
    Serial.printf("[DG] sick=%d type=%s\n", (int)dg.sick, DG_DIS_CN[dg.dis]);
    return;
  }
  if (cmd == "DANGOCURE") { dgCure(); dgSave(); render(); Serial.println("[DG] cured"); return; }
  if (cmd == "DANGORESET") { dgReset(); render(); Serial.println("[DG] reset, new egg"); return; }
}

static void dgInit() {
  Preferences p;
  bool ok = false;
  if (p.begin("rcfg", true)) {
    if (p.getBytesLength("petdan") == sizeof(dg)) {
      p.getBytes("petdan", &dg, sizeof(dg));
      ok = (dg.magic == DG_MAGIC && dg.ver == 1);
    }
    p.end();
  }
  if (!ok) { dgReset(); Serial.println("[DG] no save -> new egg"); }
  // 离线追赶：关机期间照常成长/掉状态，但上限 7 天，别让一块摆了半年的板子回来直接病危
  uint32_t nowE = (uint32_t)time(nullptr);
  if (dg.lastEpoch && nowE > dg.lastEpoch) {
    uint32_t gap = nowE - dg.lastEpoch;
    if (gap > 60) {
      if (gap > 7u * 86400u) gap = 7u * 86400u;
      dgApplyElapsed(gap);
      Serial.printf("[DG] offline %lus applied\n", (unsigned long)gap);
    }
  }
  dg.lastEpoch = nowE;
  dgLastMs = millis();
  dgSaveMs = millis();
  Serial.printf("[DG] dango ready: %s age=%lus H%d P%d E%d C%d HP%d\n",
                DG_STAGE_CN[dg.stage], (unsigned long)dg.age,
                dg.hunger, dg.happiness, dg.energy, dg.hygiene, dg.health);
}

