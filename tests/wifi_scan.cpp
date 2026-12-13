// Exercise the same scan state machine as the ESP32 build, with a simulated driver.
#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>

constexpr int WIFI_SCAN_FAILED = -2, WIFI_SCAN_RUNNING = -1, WL_IDLE_STATUS = 0;
constexpr int NET_FB_SCAN_TRIES = 3, WIFI_IF_STA = 0, WIFI_AUTH_WPA2_PSK = 3, WIFI_AUTH_OPEN = 0;
using esp_err_t = int;
constexpr int ESP_FAIL = -1, ESP_OK = 0;
struct wifi_config_t {
  struct {
    uint8_t ssid[32], password[64];
    struct { int authmode; } threshold;
  } sta;
} config;
int setResult, connections, stops;
int esp_wifi_set_config(int, wifi_config_t *c) { config = *c; return setResult; }
int esp_wifi_connect() { ++connections; return ESP_OK; }
void esp_wifi_scan_stop() { ++stops; }
void delay(int) {}
const char *esp_err_to_name(int) { return ""; }
struct {
  void printf(const char *, ...) {}
  void println(const char *) {}
} Serial;
struct {
  bool automatic = false;
  int start = WIFI_SCAN_RUNNING, result = WIFI_SCAN_RUNNING;
  void scanDelete() {}
  void disconnect(bool, bool) {}
  int status() { return WL_IDLE_STATUS; }
  void setAutoReconnect(bool on) { automatic = on; }
  int scanNetworks(bool, bool) { return start; }
  int scanComplete() { return result; }
} WiFi;
uint32_t gWifiFallbackAt, gFbT;
uint8_t gFbScanTry, gFbStage, gFbIdx, gFbN, candidates;
bool gFbBegun;
uint8_t wifiCollectCandidates() { return candidates; }

#include "../firmware/wifi_scan.h"

int main() {
  gFbStage = 1;
  WiFi.start = WIFI_SCAN_FAILED;
  assert(wifiScanTick(1) && gFbScanTry == 1);
  WiFi.start = WIFI_SCAN_RUNNING;
  assert(wifiScanTick(2) && gFbStage == 2);
  WiFi.result = WIFI_SCAN_FAILED;
  assert(wifiScanTick(3) && gFbScanTry == 2);
  WiFi.result = WIFI_SCAN_RUNNING;
  assert(wifiScanTick(4) && wifiScanTick(10003) && stops == 0);
  assert(!wifiScanTick(10004) && stops == 1 && gFbStage == 0);
  assert(WiFi.automatic && gWifiFallbackAt == 10004);

  gFbStage = 1;
  gFbScanTry = 0;
  for (int i = 0; i < 3; ++i) {
    WiFi.result = WIFI_SCAN_FAILED;
    assert(wifiScanTick(20000 + i * 2));
    assert(wifiScanTick(20001 + i * 2) == (i < 2));
  }
  assert(gFbStage == 0);
  gFbStage = 2;
  WiFi.result = 4;
  candidates = 1;
  assert(wifiScanTick(30000) && gFbStage == 3 && gFbScanTry == 0);
  gFbStage = 2;
  candidates = 0;
  assert(!wifiScanTick(40000) && gFbStage == 0 && gWifiFallbackAt == 40000);

  std::string ssid(32, 's'), pass(64, 'a');
  assert(wifiHardConnect(ssid.c_str(), pass.c_str()));
  assert(!memcmp(config.sta.ssid, ssid.data(), 32));
  assert(!memcmp(config.sta.password, pass.data(), 64));
  assert(!wifiHardConnect((ssid + "x").c_str(), ""));
  setResult = ESP_FAIL;
  assert(!wifiHardConnect("other", "") && connections == 1);
}
