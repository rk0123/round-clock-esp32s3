#pragma once
// ============================================================
//  坨坨内核 —— 直接跑上游 digipet_-esp32 的 pet.c
//
//  src/dango/ 下是上游 main/core 与 main/include 的原样拷贝，
//  只把 pet.h 改名为 dango_pet.h（避开本工程 Buddy 的 pet.h）。
//  规则、数值、成长表全部来自上游，不再自己维护一份。
//
//  为了不动 pet_ui.h（它用 dg.hunger / dg.stage 这套名字），
//  这里把状态实例仍叫 dg，类型换成上游的 pet_state_t —— 字段名
//  hunger/happiness/energy/hygiene/health/discipline/strength/
//  stage/path/asleep/sick/poops/weight 与上游完全同名。
// ============================================================
#include <Preferences.h>
#include <time.h>

// 上游是 C 源码（.c），这里在 C++ 里引用必须包 extern "C"，
// 否则链接期名字修饰对不上（pet_feed vs _Z8pet_feedP11pet_state_tb）
extern "C" {
#include "src/dango/dango_pet.h"
#include "src/dango/food.h"
#include "src/dango/career.h"
#include "src/dango/work.h"
#include "src/dango/farm.h"
#include "src/dango/shop_catalog.h"
#include "src/dango/profile.h"
#include "src/dango/weather.h"
#include "src/dango/travel.h"
#include "src/dango/travel_shop.h"
#include "src/dango/divination.h"
#include "src/dango/draw_signs.h"
#include "src/dango/i18n.h"
#include "src/dango/weapon.h"
}

// 上游枚举 -> 界面沿用的宏名
#define DG_STAT_MAX         PET_STAT_MAX
#define DG_STAGE_EGG        PET_STAGE_EGG
#define DG_STAGE_BABY       PET_STAGE_BABY
#define DG_STAGE_CHILD      PET_STAGE_CHILD
#define DG_STAGE_TEEN       PET_STAGE_TEEN
#define DG_STAGE_ADULT      PET_STAGE_ADULT
#define DG_PHASE_ACTIVE     PET_DISEASE_PHASE_ACTIVE
#define DG_PHASE_HOSPITAL   PET_DISEASE_PHASE_HOSPITAL
#define DG_HOSPITAL_SECONDS PET_DISEASE_HOSPITAL_STAY_SECONDS

static pet_state_t dg;
static pet_food_state_t dgFood;   // 食物库存（商店买进来的）
static farm_state_t     dgFarm;   // 小菜园（上游 farm.c，8 块地按阶段解锁）
static weapon_state_t   dgWeapon; // RPG 的武器（上游 weapon.c）
static work_state_t     dgWork;   // 工作中心（上游 work.c）
static travel_state_t   dgTravel; // 旅行（上游 travel.c + travel_shop.c）
static divination_state_t dgDiv;  // 占卜（上游 divination.c + draw_signs.c）

static const char *DG_STAGE_CN[5] = { "蛋", "白团", "软团", "星团", "团子王" };
static const char *DG_DIS_CN[4]   = { "健康", "感冒", "肠胃炎", "发烧" };

// 64 种食物中文名。上游 i18n 只给了 6 个通用食物名（饭团/甜挞/鱼包…），
// 背包里分不出「草莓蛋糕」和「布丁」，所以按 food.h 的枚举顺序逐条对译。
static const char *DG_FOOD_CN[PET_FOOD_COUNT] = {
  "饭团",   "莓果挞", "鱼包",   "南瓜汤", "蜂蜜奶", "能量冻",
  "丰盛便当", "星星果", "鸡肉饭", "牛肉饭", "蛋包饭", "三文鱼饭",
  "虾仁饭", "蔬菜饭", "咖喱饭", "蛋皮饭", "炒饭",   "饺子盘",
  "肉包",   "芝士意面", "番茄意面", "蘑菇意面", "土豆炖菜", "田园沙拉",
  "冒险便当", "皇家便当", "山珍便当", "海鲜便当", "米烤饭", "草莓蛋糕",
  "蜂蜜吐司", "苹果派", "奶油泡芙", "巧克力饼", "麻薯",   "布丁",
  "焦糖布丁", "水果冻", "菠萝包", "可颂",   "甜甜圈", "马卡龙",
  "棉花糖", "冰淇淋", "芝士蛋糕", "月饼",   "玉米汤", "番茄汤",
  "蘑菇茶", "莓果汁", "苹果汁", "橙汁",   "葡萄汽水", "奶油汽水",
  "柠檬茶", "奶茶",   "可可",   "拿铁",   "酸奶",   "椰子水",
  "桃汁",   "蜜瓜汽水", "彩虹浮冰", "月光茶",
};

// 7 个职业（0 = 未选）
static const char *DG_CAREER_CN[PET_CAREER_COUNT] = {
  "无职业", "探险家", "厨师", "画家", "医生", "运动员", "学者",
};

// 37 种作物，按 farm.h 的枚举顺序对译（i18n 里那套 key 要过 i18n_key，
// 这里直接把屏上要用的字提出来，省一层查表）
static const char *DG_CROP_CN[FARM_CROP_COUNT] = {
  "空地",   "三叶草", "云莓",   "太阳番茄", "星星玉米", "绒绒南瓜",
  "月光露", "圆萝卜", "薄荷叶", "水稻",   "纽扣菇", "蜂蜜豆",
  "可可豆", "彩虹菜", "泡泡生菜", "桃玉米", "莓棉花", "小茄子",
  "柠檬芽", "月萝卜", "彗星麦", "银河葡萄", "星云椒", "极光甘蓝",
  "流星土豆", "水晶黄瓜", "日落甜瓜", "云豆", "星光洋葱", "龙草",
  "星空莲", "金米",   "夜茉莉", "琥珀梨", "极光玫瑰", "梦甜瓜",
  "天空葫芦",
};

// ------------------------------------------------------------ 旅行 / 工作 / 占卜 文案
// 上游旅行目的地没有文字名（它直接画照片缩略图），本机没有那 16 张照片，
// 所以按「第 0..15 号目的地」的顺序给一套两字地名，和前 6/5/5 段的解锁门槛对齐。
static const char *DG_DEST_CN[TRAVEL_DESTINATION_COUNT] = {
  "森林", "海岸", "雪山", "沙漠", "古镇", "花田",
  "湖泊", "火山", "星空", "极地", "雨林",
  "海岛", "遗迹", "云端", "月丘", "秘境",
};
static const char *DG_SUPPLY_CN[TRAVEL_SUPPLY_COUNT] = { "便当", "莓果", "能量饮" };

static const char *DG_WORK_READY_CN(int r) {
  switch (r) {
    case WORK_READY:               return "现在就能上班";
    case WORK_READY_BUSY:          return "正在上班";
    case WORK_READY_CAREER_LOCKED: return "要成年且职业5级";
    case WORK_READY_IDLE_MODE:     return "先打开上班开关";
    case WORK_READY_NOT_SCHEDULED: return "今天不是工作日";
    case WORK_READY_OUTSIDE_WINDOW:return "不在上班时段";
    case WORK_READY_ALREADY_DONE:  return "今天已经上过班";
    case WORK_READY_CONDITION:     return "状态太差 先照顾它";
    default:                       return "还不能上班";
  }
}

// ------------------------------------------------------------ toast
static char     dgToast[48] = { 0 };
static uint32_t dgToastUntil = 0;
static void dgSay(const char *s) {
  snprintf(dgToast, sizeof(dgToast), "%s", s);
  dgToastUntil = millis() + 2200;
}

// ------------------------------------------------------------ 存档
// pet_state_t 整块 memcpy 进 NVS（约 300B，远小于单条 blob 上限）。
static Preferences dgPrefs;

static void dgSave() {
  dgPrefs.begin("rcfg", false);
  dgPrefs.putBytes("dg.st", &dg, sizeof(dg));
  dgPrefs.putBytes("dg.fd", &dgFood, sizeof(dgFood));
  dgPrefs.putBytes("dg.fm", &dgFarm, sizeof(dgFarm));
  dgPrefs.putBytes("dg.wk", &dgWork, sizeof(dgWork));
  dgPrefs.putBytes("dg.tv", &dgTravel, sizeof(dgTravel));
  dgPrefs.putBytes("dg.dv", &dgDiv, sizeof(dgDiv));
  dgPrefs.putBytes("dg.wp", &dgWeapon, sizeof(dgWeapon));
  time_t now = time(nullptr);
  if (now > 1600000000) dgPrefs.putUInt("dg.ts", (uint32_t)now);
  dgPrefs.end();
}

// ------------------------------------------------------------ tick
static uint32_t dgLastTickMs = 0;

static void dgTick() {
  uint32_t now = millis();
  if (dgLastTickMs == 0) { dgLastTickMs = now; return; }
  uint32_t dt = (now - dgLastTickMs) / 1000;
  if (dt == 0) return;
  dgLastTickMs += dt * 1000;
  if (dt > 120) dt = 120;          // 单次最多补 2 分钟，避免一次跳太多

  pet_tick_result_t r;
  pet_tick(&dg, dt, &r);
  farm_advance(&dgFarm, dt, (pet_stage_t)dg.stage);   // 作物按同一时钟长，与选中哪只宠物无关
  if (r.hatched)         dgSay("孵出来了");
  else if (r.evolved)    dgSay("长大了一阶");
  else if (r.recovered)  dgSay("痊愈了");
  else if (r.became_sick) dgSay("有点不舒服");
}

// ------------------------------------------------------------ 后台推进
// 上班 / 旅行是「挂机」活动，用户不可能一直停在宠物页等着。主循环每秒调一次
// （内部按秒节流），只推进这两件与页面无关的事；宠物自身的七项仍然只在宠物页
// 可见时衰减（v3.3 以来的手感），离线由 dg.ts 的追赶补上。
static void dgBgTick() {
  static uint32_t last = 0;
  uint32_t now = millis();
  if (!last) { last = now; return; }
  uint32_t dt = (now - last) / 1000;
  if (!dt) return;
  last += dt * 1000;
  if (dt > 120) dt = 120;
  bool dirty = false;
  if (dgWork.status == WORK_STATUS_WORKING &&
      work_tick(&dgWork, &dg, dt)) { dgSay("下班了 记得领工资"); dirty = true; }
  if (dgTravel.active &&
      travel_tick(&dgTravel, dt)) { dgSay("回到房间了"); dirty = true; }
  if (dirty) dgSave();
}

// ------------------------------------------------------------ 动作结果 -> 文案
static void dgSayResult(pet_action_result_t r) {
  switch (r) {
    case PET_ACTION_OK:            break;
    case PET_ACTION_FULL:          dgSay("已经吃饱了"); break;
    case PET_ACTION_ASLEEP:        dgSay("睡着了叫不醒"); break;
    case PET_ACTION_TOO_TIRED:     dgSay("太累了 先睡会儿"); break;
    case PET_ACTION_ALREADY_CLEAN: dgSay("已经很干净"); break;
    case PET_ACTION_RECOVERING:    dgSay("正在恢复"); break;
    case PET_ACTION_NOT_SICK:      dgSay("没有生病"); break;
    default: break;
  }
}

static void dgFeed()       { pet_action_result_t r = pet_feed(&dg, false);
                             dgSayResult(r); if (r == PET_ACTION_OK) dgSay("吃得很开心"); }
static void dgClean()      { dgSayResult(pet_clean(&dg)); }
static void dgPet()        { dgSayResult(pet_pet_pet(&dg)); }
static void dgToggleSleep(){ dgSayResult(pet_toggle_sleep(&dg)); }
static void dgTreat(int med) { pet_treat(&dg, (pet_medicine_t)med); }

// ------------------------------------------------------------ 背包喂食 / 职业
// 上游：基础喂食 pet_feed() 免费但只有饱腹；库存食物走 pet_food_feed()，
// 带偏好判定（爱吃的加成、不爱吃会拒），是商店的出口。
static void dgFeedFood(pet_food_t f) {
  bool liked = false;                     // 上游回填：是不是它现在最想吃的那口
  pet_food_result_t r = pet_food_feed(&dg, &dgFood, f, &liked);
  switch (r) {
    case PET_FOOD_RESULT_OK:
      dgSay(liked ? "正是想吃的" : "吃完了");
      break;
    case PET_FOOD_RESULT_NO_STOCK:     dgSay("包里没有这个"); break;
    case PET_FOOD_RESULT_FULL:         dgSay("已经吃饱了");   break;
    case PET_FOOD_RESULT_ASLEEP:       dgSay("睡着了不张嘴"); break;
    case PET_FOOD_RESULT_HOSPITALIZED: dgSay("在住院呢");     break;
    case PET_FOOD_RESULT_REFUSED:      dgSay("这个不爱吃");   break;
    default:                           dgSay("喂不了");       break;
  }
}

// ------------------------------------------------------------ 小菜园
// 上游 farm.c：8 块地按阶段解锁（2/4/6/8），浇水/除草/除虫都要花金币，
// 收成给作物和金币。这里只做动作转发 + 中文结果文案。
static const char *dgFarmResultText(farm_result_t r) {
  switch (r) {
    case FARM_RESULT_OK:               return "好了";
    case FARM_RESULT_LOCKED:           return "这块地还没解锁";
    case FARM_RESULT_NOT_EMPTY:        return "已经种上了";
    case FARM_RESULT_EMPTY:            return "这块地是空的";
    case FARM_RESULT_NOT_READY:        return "还没熟";
    case FARM_RESULT_NO_COINS:         return "金币不够";
    case FARM_RESULT_ALREADY_WATERED:  return "已经浇过了";
    case FARM_RESULT_ALREADY_FERTILIZED: return "已经施过肥";
    case FARM_RESULT_NEEDS_CARE:       return "先除草除虫";
    case FARM_RESULT_NOT_NEEDED:       return "现在不需要";
    case FARM_RESULT_NO_FERTILIZER:    return "没有肥料";
    default:                           return "不行";
  }
}

static void dgFarmPlant(uint8_t plot, farm_crop_t crop) {
  uint16_t coins = dg.coins;
  farm_result_t r = farm_plant(&dgFarm, plot, crop, (pet_stage_t)dg.stage, &coins);
  dg.coins = coins;
  if (r == FARM_RESULT_OK) {
    char b[40];
    snprintf(b, sizeof(b), "种下%s", DG_CROP_CN[crop]);
    dgSay(b);
  } else {
    dgSay(dgFarmResultText(r));
  }
}

static void dgFarmHarvest(uint8_t plot) {
  uint16_t coins = dg.coins;
  farm_result_t r = farm_harvest(&dgFarm, plot, (pet_stage_t)dg.stage, &coins);
  dg.coins = coins;
  if (r == FARM_RESULT_OK) {
    char b[40];
    snprintf(b, sizeof(b), "收了%s", DG_CROP_CN[dgFarm.plots[plot].crop]);
    dgSay(b);
  } else {
    dgSay(dgFarmResultText(r));
  }
}

static void dgFarmHarvestAll() {
  int n = 0;
  uint16_t coins = dg.coins;
  for (int i = 0; i < FARM_PLOT_COUNT; i++) {
    if ((int)i >= (int)farm_plot_limit((pet_stage_t)dg.stage)) break;
    if (farm_plot_ready(&dgFarm.plots[i])) {
      if (farm_harvest(&dgFarm, (uint8_t)i, (pet_stage_t)dg.stage, &coins) == FARM_RESULT_OK) n++;
    }
  }
  dg.coins = coins;
  if (n) { char b[32]; snprintf(b, sizeof(b), "收了%d 块地", n); dgSay(b); }
  else   dgSay("没有能收的");
}

// 点一块地：按当前状态决定做什么（空地不在这里处理，要先进种子页）
static void dgFarmTapPlot(uint8_t plot) {
  farm_plot_t *p = &dgFarm.plots[plot];
  uint16_t coins = dg.coins;
  farm_result_t r;
  const char *done;
  if (farm_plot_ready(p))                     { dgFarmHarvest(plot); return; }
  if (p->flags & FARM_PLOT_FLAG_PESTS)        { r = farm_clear_pests(&dgFarm, plot, &coins); done = "虫子清掉了"; }
  else if (p->flags & FARM_PLOT_FLAG_WEEDS)   { r = farm_clear_weeds(&dgFarm, plot, &coins); done = "杂草拔掉了"; }
  else if (!(p->flags & FARM_PLOT_FLAG_WATERED)) { r = farm_water(&dgFarm, plot, (pet_stage_t)dg.stage, &coins); done = "浇好水了"; }
  else                                        { dgSay("长得挺好 等等吧"); return; }
  dg.coins = coins;
  dgSay(r == FARM_RESULT_OK ? done : dgFarmResultText(r));
}

static void dgCareerAssign(pet_career_t c) {
  if (!pet_career_available(&dg)) { dgSay("还太小 长大再选"); return; }
  if (pet_career_assign(&dg, c, false)) {
    char b[32];
    snprintf(b, sizeof(b), "现在是%s", DG_CAREER_CN[c]);
    dgSay(b);
  } else {
    dgSay("换不了");
  }
}

// ------------------------------------------------------------ 时间（RTC/NTP 未对时返回 0）
// 上游三个模块（工作/占卜/每日限制）都以「本地时间 + 日序号」为节拍，
// 本机时间来源只有 esp32 的 time()，没联网时是 1970，所有判定都要先挡住。
static uint32_t dgEpoch() {
  time_t t = time(nullptr);
  return t > 1600000000 ? (uint32_t)t : 0;
}

static bool dgNowTm(struct tm *out) {
  time_t t = time(nullptr);
  if (t < 1600000000) return false;
  localtime_r(&t, out);
  return true;
}

// ------------------------------------------------------------ 工作中心
// 上游规则一条不改：成年 + 职业 5 级 + auto_work 打开 + 工作日 + 上班时段内。
// 本机只有一块屏，所以「上班中」直接把剩余秒数画在圆里，领钱也在这页。
static pet_career_t dgWorkCareer() { return pet_career_get(&dg); }

static int dgWorkReady() {
  struct tm lt;
  if (!dgNowTm(&lt)) return WORK_READY_INVALID;
  return (int)work_check_start(&dgWork, &dg, dgWorkCareer(),
                               (time_t)dgEpoch(), &lt);
}

static void dgWorkStart() {
  struct tm lt;
  if (!dgNowTm(&lt)) { dgSay("先联网对时"); return; }
  work_start_result_t r =
      work_start(&dgWork, &dg, dgWorkCareer(), (time_t)dgEpoch(), &lt);
  switch (r) {
    case WORK_START_OK:            dgSay("上班去了");      break;
    case WORK_START_LOCKED:        dgSay("要成年且职业5级"); break;
    case WORK_START_NOT_SCHEDULED: dgSay("不在上班时段");   break;
    case WORK_START_BUSY:          dgSay("还在上班呢");     break;
    default:                       dgSay(DG_WORK_READY_CN(dgWorkReady())); break;
  }
}

// 领工资：上游在 work_tick 结算那一刻就把钱打进 pet->coins 了，
// 这里只是把 REPORT 状态收掉，让画面回到可上班。
static void dgWorkClaim() {
  if (dgWork.status != WORK_STATUS_REPORT) return;
  char b[40];
  snprintf(b, sizeof(b), "工资 %d 金币", dgWork.last_salary);
  work_dismiss_report(&dgWork);
  dgSay(b);
}

// ------------------------------------------------------------ 旅行
static void dgTravelStart(uint8_t dest, uint8_t supply) {
  uint32_t seed = dgEpoch() ^ (uint32_t)millis() ^ ((uint32_t)dest << 16);
  travel_start_result_t r = travel_start(&dgTravel, &dg, dest, supply, seed);
  switch (r) {
    case TRAVEL_START_OK:           dgSay("出发了");         break;
    case TRAVEL_START_BUSY:         dgSay("还在外面");       break;
    case TRAVEL_START_LOCKED:       dgSay("长大一点才能去"); break;
    case TRAVEL_START_NOT_READY:    dgSay("现在去不了");     break;
    case TRAVEL_START_NOT_ENOUGH:   dgSay("金币不够");       break;
    case TRAVEL_START_TOO_TIRED:    dgSay("太累了 先睡会儿"); break;
    default:                        dgSay("出发失败");       break;
  }
}

static void dgTravelCollect() {
  pet_game_reward_t rw;
  if (travel_collect(&dgTravel, &dg, &rw)) {
    pet_apply_game_reward(&dg, &rw);
    char b[48];
    snprintf(b, sizeof(b), "带回 %d 金币", rw.coins);
    dgSay(b);
  }
  travel_dismiss_report(&dgTravel);
}

static void dgTravelRecall() {
  if (travel_end_early(&dgTravel)) dgSay("把它叫回来了");
}

// ------------------------------------------------------------ 占卜（求签 / 掷骰 / 起卦）
static uint32_t dgDivDay() {
  struct tm lt;
  if (!dgNowTm(&lt)) return 0;
  return divination_day_key_from_tm(&lt);
}

static void dgDivSyncDay() {
  uint32_t day = dgDivDay();
  if (day) divination_sync_day(&dgDiv, dgEpoch(), day);
}

static bool dgDivDraw(uint8_t focus) {
  uint32_t day = dgDivDay();
  if (!day) { dgSay("先联网对时"); return false; }
  uint32_t seed = divination_result_seed((uint32_t)millis() ^ dg.age_seconds,
                                         dgEpoch(), day, 0);
  if (!divination_perform_draw_focused(&dgDiv, seed, focus, dgEpoch(), day)) {
    dgSay("今天已经求过签了");
    return false;
  }
  return true;
}

static void dgDivRoll() {
  uint32_t day = dgDivDay();
  if (!day) { dgSay("先联网对时"); return; }
  bool paid = false;
  uint32_t seed = divination_result_seed((uint32_t)millis(), dgEpoch(), day, 2);
  if (!divination_roll_dice(&dgDiv, seed, dgEpoch(), day, &paid)) {
    dgSay("今天的次数用完了");
    return;
  }
  if (paid) dgSay("花 15 金币再掷一次");
}

// 起卦：六爻各掷一次，6/8 阴、7/9 阳，值直接进 divination_commit_hexagram。
static void dgDivCast() {
  uint32_t day = dgDivDay();
  if (!day) { dgSay("先联网对时"); return; }
  uint8_t values[DIVINATION_HEX_LINES];
  uint32_t s = (uint32_t)millis() * 2654435761u ^ dgEpoch();
  for (int i = 0; i < DIVINATION_HEX_LINES; i++) {
    s = s * 1664525u + 1013904223u;
    values[i] = (uint8_t)(6 + ((s >> 13) & 3));   // 6/7/8/9
  }
  if (!divination_commit_hexagram(&dgDiv, values, 0, dgEpoch(), day)) {
    dgSay("今天已经起过卦了");
  }
}
// ------------------------------------------------------------ 初始化（读档 + 离线追赶）
static void dgInit() {
  bool ok = false;
  uint32_t ts = 0;
  dgPrefs.begin("rcfg", false);
  size_t n = dgPrefs.getBytesLength("dg.st");
  if (n == sizeof(dg)) {
    dgPrefs.getBytes("dg.st", &dg, sizeof(dg));
    ok = pet_state_valid(&dg);
  }
  ts = dgPrefs.getUInt("dg.ts", 0);
  if (dgPrefs.getBytesLength("dg.fd") == sizeof(dgFood))
    dgPrefs.getBytes("dg.fd", &dgFood, sizeof(dgFood));
  else
    pet_food_state_default(&dgFood);
  if (dgPrefs.getBytesLength("dg.fm") == sizeof(dgFarm) &&
      farm_state_valid(&dgFarm))
    dgPrefs.getBytes("dg.fm", &dgFarm, sizeof(dgFarm));
  else
    farm_state_default(&dgFarm);
  if (dgPrefs.getBytesLength("dg.wp") == sizeof(dgWeapon) &&
      weapon_state_valid(&dgWeapon))
    dgPrefs.getBytes("dg.wp", &dgWeapon, sizeof(dgWeapon));
  else
    weapon_state_default(&dgWeapon);
  // 工作/旅行/占卜：块结构带内部一致性字段，读到假数据一律回默认，别信 size。
  if (dgPrefs.getBytesLength("dg.wk") == sizeof(dgWork))
    dgPrefs.getBytes("dg.wk", &dgWork, sizeof(dgWork));
  if (!work_state_valid(&dgWork)) work_state_default(&dgWork);
  if (dgPrefs.getBytesLength("dg.tv") == sizeof(dgTravel))
    dgPrefs.getBytes("dg.tv", &dgTravel, sizeof(dgTravel));
  if (!travel_state_valid(&dgTravel)) travel_state_default(&dgTravel);
  if (dgPrefs.getBytesLength("dg.dv") == sizeof(dgDiv))
    dgPrefs.getBytes("dg.dv", &dgDiv, sizeof(dgDiv));
  if (!divination_state_valid(&dgDiv)) divination_state_default(&dgDiv);
  dgPrefs.end();

  // 上游文案中英双语，本机全中文屏，强制 ZH（不给设置项：屏幕就这么大）。
  i18n_set_language(APP_LANGUAGE_ZH);

  if (!ok) {
    pet_state_new(&dg, PET_PATH_BALANCED);
    pet_food_state_default(&dgFood);
    farm_state_default(&dgFarm);
    Serial.printf("[DG] new pet: stage=%d path=%d size=%u\n",
                  dg.stage, dg.path, (unsigned)sizeof(dg));
    dgLastTickMs = millis();
    return;
  }

  // 离线追赶：按墙钟补算。上限 7 天，超过按 7 天算（否则一开机就全死）
  time_t now = time(nullptr);
  if (now > 1600000000 && ts > 1600000000 && (uint32_t)now > ts) {
    uint32_t gap = (uint32_t)now - ts;
    if (gap > 7u * 86400u) gap = 7u * 86400u;
    if (gap > 10) {
      pet_tick_result_t r;
      pet_tick(&dg, gap, &r);
      Serial.printf("[DG] offline catch-up %us -> hunger=%d happiness=%d\n",
                    (unsigned)gap, dg.hunger, dg.happiness);
    }
  }
  dgLastTickMs = millis();
  Serial.printf("[DG] loaded: stage=%d age=%us hunger=%d coins=%d\n",
                dg.stage, (unsigned)dg.age_seconds, dg.hunger, dg.coins);
}

// ------------------------------------------------------------ 串口命令
static void dgCmd(const String &line) {
  String up = line; up.trim(); up.toUpperCase();
  if (up == "DANGO") {
    Serial.printf("[DG] stage=%d(%s) path=%d age=%us hunger=%d happy=%d energy=%d "
                  "hygiene=%d health=%d disc=%d str=%d coins=%d poops=%d sick=%d "
                  "phase=%d treat=%us weight=%d\n",
                  dg.stage, DG_STAGE_CN[dg.stage > 4 ? 4 : dg.stage], dg.path,
                  (unsigned)dg.age_seconds, dg.hunger, dg.happiness, dg.energy,
                  dg.hygiene, dg.health, dg.discipline, dg.strength, dg.coins,
                  dg.poops, dg.sick, dg.disease_phase, (unsigned)dg.treatment_seconds,
                  dg.weight);
    return;
  }
  if (up == "DANGOFEED")  { dgFeed();        dgSave(); render(); Serial.println("[DG] feed");  return; }
  if (up == "DANGOCLEAN") { dgClean();       dgSave(); render(); Serial.println("[DG] clean"); return; }
  if (up == "DANGOPET")   { dgPet();         dgSave(); render(); Serial.println("[DG] pet");   return; }
  if (up == "DANGOSLEEP") { dgToggleSleep(); dgSave(); render(); Serial.println("[DG] sleep"); return; }
  if (up == "DANGOCURE")  {
    dg.sick = 0; dg.disease_type = 0; dg.disease_phase = 0;
    dg.treatment_seconds = 0; dg.failed_treatments = 0;
    dgSave(); render(); Serial.println("[DG] cured"); return;
  }
  if (up == "DANGORESET") {
    pet_state_new(&dg, PET_PATH_BALANCED); dgSave(); render();
    Serial.println("[DG] reset to egg"); return;
  }
  if (up.startsWith("DANGOSTAGE ")) {
    int s = up.substring(11).toInt();
    if (s >= 0 && s <= 4) {
      dg.stage = (uint8_t)s;
      if (s == PET_STAGE_EGG) dg.age_seconds = 0;
      else dg.age_seconds = PET_EGG_SECONDS + 3600u * (uint32_t)s;
      dgSave(); render();
      Serial.printf("[DG] stage forced %d\n", s);
    }
    return;
  }
  if (up.startsWith("DANGOSICK ")) {
    int d = up.substring(10).toInt();
    if (d >= 1 && d <= 3) {
      dg.sick = 1; dg.disease_type = (uint8_t)d;
      dg.disease_phase = PET_DISEASE_PHASE_ACTIVE;
      dg.disease_seconds = 0; dg.treatment_seconds = 0; dg.failed_treatments = 0;
      dgSave(); render();
      Serial.printf("[DG] sick=%s\n", DG_DIS_CN[d]);
    }
    return;
  }
  if (up == "DANGOFARM") {
    Serial.printf("[DG] farm lim=%d ready=%d exp=%u harvests=%u coins=%d\n",
                  (int)farm_plot_limit((pet_stage_t)dg.stage), (int)farm_ready_count(&dgFarm),
                  (unsigned)dgFarm.experience, (unsigned)dgFarm.harvests, dg.coins);
    for (int i = 0; i < FARM_PLOT_COUNT; i++) {
      farm_plot_t *p = &dgFarm.plots[i];
      Serial.printf("  plot%d crop=%d(%s) prog=%d%% flags=0x%02X ready=%d\n",
                    i, p->crop, DG_CROP_CN[p->crop], (int)farm_plot_progress(p),
                    p->flags, (int)farm_plot_ready(p));
    }
    return;
  }
  if (up.startsWith("FARMPLANT ")) {          // FARMPLANT <地号> <作物号>
    int sp = up.indexOf(' ', 10);
    int plot = up.substring(10, sp).toInt();
    int crop = up.substring(sp + 1).toInt();
    if (plot >= 0 && plot < FARM_PLOT_COUNT && crop > 0 && crop < FARM_CROP_COUNT) {
      dgFarmPlant((uint8_t)plot, (farm_crop_t)crop);
      dgSave(); render();
      Serial.printf("[DG] plant plot%d crop%d\n", plot, crop);
    }
    return;
  }
  if (up == "FARMHARVEST") { dgFarmHarvestAll(); dgSave(); render(); return; }

  // ---- 工作中心 ----
  if (up == "DANGOWORK") {
    Serial.printf("[DG] work status=%d career=%d auto=%d remain=%us salary=%d "
                  "total=%u shifts=%u ready=%d\n",
                  dgWork.status, dgWork.career, dgWork.auto_work,
                  (unsigned)dgWork.remaining_seconds, dgWork.last_salary,
                  (unsigned)dgWork.total_salary, (unsigned)dgWork.shifts_completed,
                  dgWorkReady());
    return;
  }
  if (up.startsWith("DANGOWORK ")) {          // DANGOWORK ON|OFF
    dgWork.auto_work = up.endsWith("ON") ? 1 : 0;
    dgSave(); render();
    Serial.printf("[DG] auto_work=%d\n", dgWork.auto_work);
    return;
  }
  if (up == "WORKSTART") { dgWorkStart(); dgSave(); render();
    Serial.printf("[DG] work status=%d remain=%us\n", dgWork.status,
                  (unsigned)dgWork.remaining_seconds); return; }
  if (up == "WORKFORCE") {                     // 验收用：跳过班表/时段直接开一班
    pet_career_t c = dgWorkCareer();
    const work_schedule_t *sc = work_schedule(c);
    if (!sc || sc->duration_minutes == 0) { Serial.println("[DG] no career"); return; }
    dgWork.status = WORK_STATUS_WORKING;
    dgWork.career = (uint8_t)c;
    dgWork.performance = 80;
    dgWork.remaining_seconds = sc->duration_minutes * 60u;
    dgSave(); render();
    Serial.printf("[DG] work forced %us\n", (unsigned)dgWork.remaining_seconds);
    return;
  }
  if (up == "WORKDONE") {                      // 把这一班直接跑完，便于验收
    if (dgWork.status == WORK_STATUS_WORKING) {
      work_tick(&dgWork, &dg, dgWork.remaining_seconds + 1);
    }
    dgSave(); render();
    Serial.printf("[DG] work status=%d salary=%d coins=%d\n", dgWork.status,
                  dgWork.last_salary, dg.coins);
    return;
  }
  if (up.startsWith("DANGOMASTER ")) {         // 熟练度直给（验收用）
    int m = up.substring(12).toInt();
    if (m < 0) m = 0; if (m > 63) m = 63;
    dg.accessories = (uint16_t)((dg.accessories & ~PET_CAREER_XP_MASK) |
                                ((uint16_t)m << PET_CAREER_XP_SHIFT));
    dgSave(); render();
    Serial.printf("[DG] mastery=%d level=%d\n", pet_career_mastery(&dg),
                  pet_career_level(&dg));
    return;
  }

  // ---- 旅行 ----
  if (up == "DANGOTRAVEL") {
    Serial.printf("[DG] travel active=%d remain=%us dest=%d supply=%d report=%d "
                  "coins_earned=%u trips=%u photos=%u souvenirs=%u stamps=%u badges=%u\n",
                  dgTravel.active, (unsigned)dgTravel.remaining_seconds,
                  dgTravel.destination, dgTravel.supply, dgTravel.report_ready,
                  (unsigned)dgTravel.coins_earned, (unsigned)dgTravel.trips,
                  (unsigned)travel_photo_variant_count(&dgTravel),
                  (unsigned)travel_souvenir_variant_count(&dgTravel),
                  (unsigned)dgTravel.memory_stamps, (unsigned)dgTravel.travel_badges);
    return;
  }
  if (up.startsWith("TRAVELSTART ")) {         // TRAVELSTART <目的地> <便当>
    int sp = up.indexOf(' ', 12);
    int dest = up.substring(12, sp).toInt();
    int sup  = up.substring(sp + 1).toInt();
    if (dest >= 0 && dest < TRAVEL_DESTINATION_COUNT && sup >= 0 && sup < TRAVEL_SUPPLY_COUNT) {
      dgTravelStart((uint8_t)dest, (uint8_t)sup);
      dgSave(); render();
      Serial.printf("[DG] travel active=%d remain=%us\n", dgTravel.active,
                    (unsigned)dgTravel.remaining_seconds);
    }
    return;
  }
  if (up == "TRAVELDONE") {
    if (dgTravel.active) travel_tick(&dgTravel, dgTravel.remaining_seconds + 1);
    dgSave(); render();
    Serial.printf("[DG] travel report=%d coins=%u\n", dgTravel.report_ready,
                  (unsigned)travel_reward_coins(&dgTravel));
    return;
  }

  // ---- 占卜 ----
  if (up == "DANGODIV") {
    Serial.printf("[DG] div draw_day=%u hex_day=%u dice_day=%u fortune=%d focus=%d "
                  "lucky=%d hex=%d dice=%d/%d/%d free_used=%d\n",
                  (unsigned)dgDiv.draw_day, (unsigned)dgDiv.hex_day,
                  (unsigned)dgDiv.dice_day, dgDiv.draw_fortune, dgDiv.draw_focus,
                  dgDiv.draw_lucky_number, dgDiv.hex_number,
                  dgDiv.dice_values[0], dgDiv.dice_values[1], dgDiv.dice_values[2],
                  dgDiv.dice_free_used);
    return;
  }
  if (up == "DIVDRAW")  { dgDivDraw(0); dgSave(); render();
    Serial.printf("[DG] div fortune=%d sign=%d\n", dgDiv.draw_fortune,
                  draw_sign_pick(dgDiv.draw_fortune, dgDiv.draw_focus,
                                 dgDiv.draw_lucky_number)); return; }
  if (up == "DIVDICE")  { dgDivRoll(); dgSave(); render(); return; }
  if (up == "DIVCAST")  { dgDivCast(); dgSave(); render();
    Serial.printf("[DG] div hex=%d\n", dgDiv.hex_number); return; }
  if (up == "DIVRESET") {
    divination_state_default(&dgDiv); dgSave(); render();
    Serial.println("[DG] div reset"); return;
  }
  Serial.println("[DG] unknown (DANGO|FEED|CLEAN|PET|SLEEP|CURE|RESET|STAGE n|SICK n|FARM|DANGOFARM)");
}
