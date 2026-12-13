#pragma once
// ============================================================================
//  运行时配置（NVS / Preferences）
//  刷机后不用重新编译，串口发命令即可设置 Wi-Fi 与彩云天气 token。
//     HELP                 查看命令
//     SHOW                 查看当前配置
//     WIFI <ssid> <pass>   设置 Wi-Fi（ssid 不支持空格）
//     TOKEN <彩云token>    设置彩云天气 v2.6 token
//     CLEAR                清空 NVS，回落到 config.h 里的编译期默认值
//     REBOOT               重启生效
//  注意：串口是 USB CDC，命令以回车结尾；波特率任意（USB CDC 不依赖波特率）。
// ============================================================================
#include <Arduino.h>
#include <Preferences.h>
#include <nvs.h>
#include <nvs_flash.h>
#include <esp_err.h>
#include "config.h"

struct RuntimeCfg {
  String ssid;
  String pass;
  String token;
};
static RuntimeCfg gCfg;
static Preferences gPrefs;
static String gCmdBuf;

// 由 main.cpp 实现的扩展命令（PAGE / SHOT），返回 true 表示已处理
bool cfgExtra(const String &line);

// ---------------------------------------------------------------- 存储分区
// v3.11：用户配置从默认 nvs 搬到 512KB 的 nvs_data。
// 原因：默认 nvs 只有 20KB / 630 条目，Wi-Fi 驱动、蓝牙、各种驱动都往里写；
// 塞满之后 Preferences.putString 直接返回 ESP_ERR_NVS_NOT_ENOUGH_SPACE ——
// 表现就是"设置改了、重启又变回去"，而且 esp_wifi_set_config 也会因为写不进
// NVS 而返回错误（Arduino 的 WiFi.begin 一看这个错误就放弃连接，界面只留 OFFILINE）。
static bool cfgPartReady = false;
static void cfgPartInit() {
  if (cfgPartReady) return;
  nvs_flash_init_partition("nvs_data");   // 重复初始化返回 ESP_ERR_INVALID_STATE，无妨
  cfgPartReady = true;
}
#define CFG_BEGIN() do { cfgPartInit(); gPrefs.begin("rcfg", false, "nvs_data"); } while (0)

static void cfgSet(const char *key, const String &val);      // 定义在下面
static void cfgSetInt(const char *key, int v);               // 同上

// 首次运行把默认 nvs 里的 rcfg 逐键搬过来（字符串 / 整数 / blob 三类就够用）
static void cfgMigrateLegacy() {
  const bool haveNew = gPrefs.isKey("ssid") || gPrefs.isKey("wbook") || gPrefs.isKey("bright");
  if (haveNew) {
    // 新分区已经有数据 = 以前迁过。这里只做收尾：把默认 nvs 里那份废弃的 rcfg 清掉。
    nvs_handle_t h;
    if (nvs_open("rcfg", NVS_READWRITE, &h) == ESP_OK) {
      if (nvs_erase_all(h) == ESP_OK) {
        nvs_commit(h);
        Serial.println("[CFG] cleared legacy rcfg from default nvs");
      }
      nvs_close(h);
    }
    return;
  }
  nvs_handle_t old;
  if (nvs_open("rcfg", NVS_READONLY, &old) != ESP_OK) return;
  int moved = 0;
  nvs_iterator_t it = NULL;
  esp_err_t err = nvs_entry_find("nvs", "rcfg", NVS_TYPE_ANY, &it);
  while (err == ESP_OK) {
    nvs_entry_info_t info;
    nvs_entry_info(it, &info);
    if (info.type == NVS_TYPE_STR) {
      size_t len = 0;
      if (nvs_get_str(old, info.key, NULL, &len) == ESP_OK && len > 1) {
        char *buf = (char *)malloc(len);
        if (buf) {
          if (nvs_get_str(old, info.key, buf, &len) == ESP_OK) {
            cfgSet(info.key, String(buf));
            moved++;
          }
          free(buf);
        }
      }
    } else if (info.type == NVS_TYPE_I32) {
      int32_t v = 0;
      if (nvs_get_i32(old, info.key, &v) == ESP_OK) { cfgSetInt(info.key, (int)v); moved++; }
    } else if (info.type == NVS_TYPE_U8) {
      uint8_t v = 0;
      if (nvs_get_u8(old, info.key, &v) == ESP_OK) { cfgSetInt(info.key, (int)v); moved++; }
    } else if (info.type == NVS_TYPE_BLOB) {
      size_t len = 0;
      if (nvs_get_blob(old, info.key, NULL, &len) == ESP_OK && len > 0) {
        void *buf = malloc(len);
        if (buf) {
          if (nvs_get_blob(old, info.key, buf, &len) == ESP_OK) {
            gPrefs.begin("rcfg", false, "nvs_data");
            gPrefs.putBytes(info.key, buf, len);
            gPrefs.end();
            moved++;
          }
          free(buf);
        }
      }
    }
    err = nvs_entry_next(&it);
  }
  nvs_release_iterator(it);
  nvs_close(old);
  Serial.printf("[CFG] migrated %d key(s) from default nvs to nvs_data\n", moved);
  // 搬完就清空旧命名空间：默认 nvs 只有 20KB/630 条目，Wi-Fi 驱动把 AP 配置也存在
  // 这里（nvs.net80211）。空间不够时 esp_wifi_set_config 直接返回
  // ESP_ERR_NVS_NOT_ENOUGH_SPACE，Arduino 的 begin() 见错就放弃 —— 症状是开机
  // 永远连不上、连 disconnect reason 都是 0（根本没有连接事件）。
  nvs_handle_t h;
  if (nvs_open("rcfg", NVS_READWRITE, &h) == ESP_OK) {
    if (nvs_erase_all(h) == ESP_OK) {
      nvs_commit(h);
      Serial.println("[CFG] legacy rcfg cleared, free space back to default nvs");
    }
    nvs_close(h);
  }
}

static void cfgLoad() {
  CFG_BEGIN();
  cfgMigrateLegacy();                     // 只在新区为空时动手
  gCfg.ssid  = gPrefs.getString("ssid",  WIFI_SSID);
  gCfg.pass  = gPrefs.getString("pass",  WIFI_PASS);
  gCfg.token = gPrefs.getString("token", CAIYUN_TOKEN);
  gPrefs.end();
  Serial.printf("[CFG] wifi='%s'  caiyun=%s\n",
                gCfg.ssid.c_str(), gCfg.token.length() ? "SET" : "EMPTY(演示天气)");
}

static void cfgSet(const char *key, const String &val) {
  CFG_BEGIN();
  size_t n = gPrefs.putString(key, val);
  gPrefs.end();
  if (n == 0) Serial.printf("[CFG] !! save '%s' failed (NVS full?)\n", key);
}

static String cfgGetStr(const char *key, const String &def = "") {
  CFG_BEGIN();
  String v = gPrefs.getString(key, def);
  gPrefs.end();
  return v;
}

// 整型配置（亮度 / 音量等），设置页里改完立即落盘
static int cfgGetInt(const char *key, int def) {
  CFG_BEGIN();
  int v = gPrefs.getInt(key, def);
  gPrefs.end();
  return v;
}
static void cfgSetInt(const char *key, int v) {
  CFG_BEGIN();
  gPrefs.putInt(key, v);
  gPrefs.end();
}

static void cfgShow() {
  Serial.println("---- runtime config ----");
  Serial.printf("  WIFI_SSID   : %s\n", gCfg.ssid.c_str());
  Serial.printf("  WIFI_PASS   : %s\n", gCfg.pass.length() ? "********" : "(empty)");
  Serial.printf("  CAIYUN_TOKEN: %s\n", gCfg.token.length() ? "SET" : "(empty)");
  Serial.printf("  BRIGHT      : %d %%   VOLUME: %d/21\n",
                cfgGetInt("bright", BACKLIGHT_LEVEL), cfgGetInt("vol", 16));
  Serial.printf("  CITY        : %s  (%.5f, %.5f)   radar %d nm\n",
                CITIES[gCityIdx].name, gHomeLat, gHomeLon, RADAR_RADIUS_NM);
  Serial.printf("  POMODORO    : focus %d min (presets 15 / 25 / 45)\n",
                cfgGetInt("pomofocus", POMO_FOCUS_MIN));
  Serial.printf("  CLOCK FACE  : %s (0=analog 1=digital)\n",
                cfgGetInt("face", 0) ? "DIGITAL" : "ANALOG");
  Serial.printf("  refresh     : weather %lu min / adsb %lu s\n",
                (unsigned long)(WX_REFRESH_MS / 60000UL), (unsigned long)(ADSB_REFRESH_MS / 1000UL));
  Serial.println("------------------------");
}

static void cfgHandle(const String &raw) {
  String line = raw;
  line.trim();
  if (line.length() == 0) return;
  String up = line; up.toUpperCase();

  if (up == "HELP") {
    Serial.println("Commands: SHOW | STATUS | WIFI <ssid> <pass> | TOKEN <token> | CLEAR | REBOOT");
    Serial.println("          AP (captive portal) | WIFI (on-device setup page) | WIFIK (kb demo)");
    Serial.println("          SETTINGS (settings page) | BRIGHT <10..100> | VOL <0..21>");
    Serial.println("          TONE [freq] [ms]  (offline WAV test: I2S -> ES8311 -> PA -> speaker)");
    Serial.println("Audio:    PLAY | STOP | AUD (health dump) | SRC <0=radio 1=music 2=podcast> | TRACK <1..n>");
    Serial.println("          TFSCAN | TFTEST (write+play 2s WAV) | TFTESTCN (Chinese filename, verifies UTF-8)");
    Serial.println("          POD / PODFEED [1..6 | rss-url] | PODADD <name> <url> | PODCLEAR");
    Serial.println("          Sources: RADIO=12 named in Chinese, MUSIC=SD_MMC UTF-8 names, PODCAST=6 Xiaoyuzhou feeds");
    Serial.println("          PODFEED 1=无聊斋 2=谐星聊天会 3=李诞 4=忽左忽右 5=半拿铁 6=半拿铁周刊");
    Serial.println("Location: CITY (list) | CITY <1..N> | CITY <中文名>  -> weather + ADS-B re-fetch");
    Serial.println("          PLANES (dump radar contacts: LIVE / STALE, no demo targets)");
    Serial.println("Power:    BAT (BQ27220 fuel gauge raw dump: SOC / voltage / current / charging)");
    Serial.println("          BATF <0..100> [0|1] (force battery cell display for visual check; BATF -1 = real)");
    Serial.println("Time:     RTC (PCF85063 @0x51 raw 0x04..0x0A + usable?) | SETTIME 2026-11-15 23:30[:00]");
    Serial.println("          RTCD <reg> [len] / RTCW <reg> <b0> [b1..] (raw register peek/poke, hex)");
    Serial.println("          NTP is only used when online (~every 3 h); offline boot uses RTC, else last NVS time");
    Serial.println("          PAGE <0..13> | SHOT (dump 360x360 RGB565 framebuffer) | WDAY <0..6> (force weekday)");
    Serial.println("          FACE [0|1] (home clock: 0 analog / 1 digital; also settings FACE card)");
    Serial.println("          LANG [0|1] (digital face text: 0 中文 / 1 English; also settings LANG card)");
    Serial.println("          LOCK (screen off / on) | BTN (inject a BOOT-button press: only way to WAKE)");
    Serial.println("          Pomodoro: POMO <15|25|45> (focus preset; touch ignored while locked)");
    Serial.println("          TAP <x> <y> (inject a tap) | SWIPE <x1> <y1> <x2> <y2> (inject a swipe)");
    Serial.println("          MIC (state) | MICTEST [1..20] (record N s: samples/peak/rms) | MICPIN (pin edge diag)");
    Serial.println("Cloud:    BAILIAN [key] | QWEN <text> | AI | AICANCEL | ASRTODO | XZBIND | XZSTATUS");
    Serial.println("Buddy:    PET | PETDEMO | PETSTATE <0..6> | PETNEXT | PETAPPROVE | PETDENY");
    Serial.println("          PETDIZZY | PETHEART | PETJSON <json>  (raw JSON line also accepted)");
    Serial.println("          WBCLOUD <url> <token> | WBCLOUDOFF | WBCLOUDSTAT | WBCLOUDNOW (WiFi relay)");
    Serial.println("Gesture:  home: LEFT/RIGHT -> app grid, UP -> switch clock face (system layer, no back)");
    Serial.println("          every other page: ANY swipe = back ONE level (app -> app grid -> home)");
    Serial.println("          pet page: 12 sub-pages pop one by one (game list -> game, shop -> hub -> home)");
    Serial.println("          lists (wifi / recorder / library) keep UP/DOWN for paging, L/R still = back");
    Serial.println("No Wi-Fi saved? Settings page (app grid) -> first row WIFI, or serial WIFI. AP command still works.");
    Serial.println("Config changes take effect after REBOOT (or power cycle).");
  } else if (up == "SHOW") {
    cfgShow();
  } else if (up == "REBOOT") {
    Serial.println("[CFG] rebooting...");
    delay(200);
    ESP.restart();
  } else if (up == "CLEAR") {
    gPrefs.begin("rcfg", false); gPrefs.clear(); gPrefs.end();
    // 内存态也要回落，否则 SHOW 会显示已经清掉的旧值
    gCfg.ssid  = WIFI_SSID;
    gCfg.pass  = WIFI_PASS;
    gCfg.token = CAIYUN_TOKEN;
    gCityIdx = 0; gHomeLat = HOME_LAT; gHomeLon = HOME_LON;
    Serial.println("[CFG] cleared, reboot to use config.h defaults");
  } else if (up.startsWith("TOKEN ")) {
    String v = line.substring(6); v.trim();
    cfgSet("token", v);
    gCfg.token = v;
    Serial.printf("[CFG] token saved (%d chars), REBOOT to apply\n", v.length());
  } else if (up.startsWith("WIFI ")) {
    String rest = line.substring(5); rest.trim();
    int sp = rest.indexOf(' ');
    String s = (sp < 0) ? rest : rest.substring(0, sp);
    String p = (sp < 0) ? ""    : rest.substring(sp + 1);
    p.trim();
    cfgSet("ssid", s); cfgSet("pass", p);
    gCfg.ssid = s; gCfg.pass = p;
    Serial.printf("[CFG] wifi '%s' saved, REBOOT to apply\n", s.c_str());
  } else if (!cfgExtra(line)) {
    Serial.printf("[CFG] unknown: %s (try HELP)\n", line.c_str());
  }
}

static void cfgPoll() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      if (gCmdBuf.length()) { cfgHandle(gCmdBuf); gCmdBuf = ""; }
    } else if (gCmdBuf.length() < 1200) {   // WorkBuddy 心跳 JSON 可能带 entries/prompt，220 会截断
      gCmdBuf += c;
    }
  }
}
