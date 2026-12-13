#pragma once

// v3.11 仍将这些模块的更新写回默认分区。发生冲突时以它们的旧分区值为准，
// 其他键（如 Wi-Fi、亮度、天气）保留 nvs_data 中用户后来修改的值。
static bool cfgLegacyWriter(const char *key) {
  return !strncmp(key, "todo.", 5) || !strcmp(key, "wd.prog") ||
         !strcmp(key, "wd.srs") ||
         !strcmp(key, "podmg") || !strcmp(key, "podlist") ||
         !strcmp(key, "batmah") || !strcmp(key, "batsoc");
}

static bool cfgCopyKey(nvs_handle_t old, nvs_handle_t dst, const nvs_entry_info_t &info) {
  const char *key = info.key;
  if (info.type == NVS_TYPE_I32) {
    int32_t v;
    return nvs_get_i32(old, key, &v) == ESP_OK && nvs_set_i32(dst, key, v) == ESP_OK;
  }
  if (info.type == NVS_TYPE_U8) {
    uint8_t v;
    return nvs_get_u8(old, key, &v) == ESP_OK && nvs_set_u8(dst, key, v) == ESP_OK;
  }
  const bool str = info.type == NVS_TYPE_STR;
  if (!str && info.type != NVS_TYPE_BLOB) return false;
  size_t len = 0;
  esp_err_t err = str ? nvs_get_str(old, key, nullptr, &len)
                      : nvs_get_blob(old, key, nullptr, &len);
  if (err != ESP_OK) return false;
  char *buf = (char *)malloc(len ? len : 1);
  if (!buf) return false;
  bool ok = str ? (nvs_get_str(old, key, buf, &len) == ESP_OK &&
                   nvs_set_str(dst, key, buf) == ESP_OK)
                : (nvs_get_blob(old, key, buf, &len) == ESP_OK &&
                   nvs_set_blob(dst, key, buf, len) == ESP_OK);
  free(buf);
  return ok;
}

static bool cfgClearLegacy() {
  nvs_handle_t old;
  esp_err_t err = nvs_open("rcfg", NVS_READONLY, &old);
  if (err == ESP_ERR_NVS_NOT_FOUND) return true;
  if (err != ESP_OK) return false;
  nvs_close(old);
  if (nvs_open("rcfg", NVS_READWRITE, &old) != ESP_OK) return false;
  bool ok = nvs_erase_all(old) == ESP_OK && nvs_commit(old) == ESP_OK;
  nvs_close(old);
  return ok;
}

static bool cfgMigrateLegacy(Preferences &prefs) {
  nvs_handle_t old, dst;
  esp_err_t err = nvs_open("rcfg", NVS_READONLY, &old);
  if (err == ESP_ERR_NVS_NOT_FOUND) return true;
  if (err != ESP_OK) return false;
  if (nvs_open_from_partition(cfgPartition, "rcfg", NVS_READWRITE, &dst) != ESP_OK) {
    nvs_close(old);
    return false;
  }
  nvs_iterator_t it = nullptr;
  err = nvs_entry_find("nvs", "rcfg", NVS_TYPE_ANY, &it);
  bool haveEntries = false;
  while (err == ESP_OK) {
    haveEntries = true;
    nvs_entry_info_t info;
    if (nvs_entry_info(it, &info) != ESP_OK) break;
    if ((cfgLegacyWriter(info.key) || !prefs.isKey(info.key)) &&
        !cfgCopyKey(old, dst, info)) break;
    err = nvs_entry_next(&it);
  }
  nvs_release_iterator(it);
  nvs_close(old);
  // 只有正常遍历结束且目标已提交，才允许清理源分区。
  bool ok = err == ESP_ERR_NVS_NOT_FOUND && nvs_commit(dst) == ESP_OK;
  nvs_close(dst);
  return ok && (!haveEntries || cfgClearLegacy());
}
