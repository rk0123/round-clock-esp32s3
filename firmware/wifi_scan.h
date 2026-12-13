#pragma once

// ESP-IDF 的 SSID 和密码字段允许刚好填满，此时没有额外的 NUL 字节。
static bool wifiHardConnect(const char *ssid, const char *pass) {
  wifi_config_t conf = {};
  if (!ssid || !*ssid || strlen(ssid) > sizeof(conf.sta.ssid) ||
      (pass && strlen(pass) > sizeof(conf.sta.password))) return false;
  memcpy(conf.sta.ssid, ssid, strlen(ssid));
  if (pass && *pass) {
    memcpy(conf.sta.password, pass, strlen(pass));
    conf.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
  } else {
    conf.sta.threshold.authmode = WIFI_AUTH_OPEN;
  }
  esp_err_t e1 = esp_wifi_set_config(WIFI_IF_STA, &conf);
  esp_err_t e2 = ESP_FAIL;
  for (int i = 0; e1 == ESP_OK && i < 5; i++) {  // ESP_ERR_WIFI_STATE：驱动还在退出上一次 connecting
    e2 = esp_wifi_connect();
    if (e2 == ESP_OK) break;
    delay(150);
  }
  Serial.printf("[NET] '%s' passLen=%d status=%d set_config=%s connect=%s\n",
                ssid, pass ? (int)strlen(pass) : 0, (int)WiFi.status(),
                esp_err_to_name(e1), esp_err_to_name(e2));
  return e1 == ESP_OK && e2 == ESP_OK;
}

// 启动失败、异步失败和超时共用同一轮重试预算。
static bool wifiScanFailed(uint32_t now) {
  WiFi.scanDelete();
  ++gFbScanTry;
  Serial.printf("[NET] scan failed (%u/%u)\n", gFbScanTry, NET_FB_SCAN_TRIES);
  if (gFbScanTry >= NET_FB_SCAN_TRIES) {
    gFbStage = 0;
    gWifiFallbackAt = now;
    WiFi.setAutoReconnect(true);
    return false;
  }
  WiFi.disconnect(false, false);
  gFbStage = 1;
  gFbT = now;
  return true;
}

static bool wifiScanTick(uint32_t now) {
  // ── 阶段 1：断开 STA，等它真的回到 IDLE
  if (gFbStage == 1) {
    if (WiFi.status() != WL_IDLE_STATUS && now - gFbT < 1500) return true;
    int r = WiFi.scanNetworks(true, false);      // 异步，别卡主循环
    if (r == WIFI_SCAN_FAILED) return wifiScanFailed(now);
    gFbStage = 2; gFbT = now;
    Serial.println("[NET] 已发起扫描（STA 已停下）");
    return true;
  }

  // ── 阶段 2：等扫描结果
  if (gFbStage == 2) {
    int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING && now - gFbT < 10000) return true;
    if (n == WIFI_SCAN_RUNNING) esp_wifi_scan_stop();
    if (n < 0) return wifiScanFailed(now);
    gFbN = wifiCollectCandidates();
    WiFi.scanDelete();
    Serial.printf("[NET] 扫描到 %d 个 AP，密码簿里扫得到 %u 个\n", n, (unsigned)gFbN);
    gFbScanTry = 0;
    if (!gFbN) {
      gFbStage = 0;
      gWifiFallbackAt = now;
      WiFi.setAutoReconnect(true);
      Serial.println("[NET] 没有可用的已保存网络（5 分钟后再试）");
      return false;
    }
    gFbIdx = 0; gFbT = now; gFbStage = 3; gFbBegun = false;
    return true;
  }
  return false;
}
