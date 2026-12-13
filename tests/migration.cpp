// Host-side NVS double. Compile with g++ -std=c++17 tests/migration.cpp -o /tmp/migration
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <variant>

using Value = std::variant<std::string, int32_t, uint8_t, std::basic_string<uint8_t>>;
using Store = std::map<std::string, Value>;
using nvs_handle_t = Store *;
using esp_err_t = int;
enum { NVS_TYPE_STR, NVS_TYPE_I32, NVS_TYPE_U8, NVS_TYPE_BLOB, NVS_TYPE_ANY };
enum { ESP_OK, ESP_ERR_NVS_NOT_FOUND, ERROR, NVS_READONLY, NVS_READWRITE };
struct nvs_entry_info_t { const char *key; int type; };
using nvs_iterator_t = Store::iterator *;
Store oldData, newData;
const char *cfgPartition = "nvs_data";
bool failOpen, failCommit, failNext;
std::string failKey;
struct Preferences {
  bool isKey(const char *key) { return newData.count(key); }
};
int nvs_open(const char *, int, nvs_handle_t *h) { *h = &oldData; return ESP_OK; }
int nvs_open_from_partition(const char *, const char *, int, nvs_handle_t *h) {
  *h = &newData;
  return failOpen ? ERROR : ESP_OK;
}
void nvs_close(nvs_handle_t) {}
int nvs_commit(nvs_handle_t h) { return failCommit && h == &newData ? ERROR : ESP_OK; }
int nvs_erase_all(nvs_handle_t h) { h->clear(); return ESP_OK; }
int nvs_entry_find(const char *, const char *, int, nvs_iterator_t *it) {
  if (oldData.empty()) return ESP_ERR_NVS_NOT_FOUND;
  *it = new Store::iterator(oldData.begin());
  return ESP_OK;
}
int nvs_entry_info(nvs_iterator_t it, nvs_entry_info_t *info) {
  *info = {(*it)->first.c_str(), int((*it)->second.index())};
  return ESP_OK;
}
int nvs_entry_next(nvs_iterator_t *it) {
  if (failNext) return ERROR;
  return ++**it == oldData.end() ? ESP_ERR_NVS_NOT_FOUND : ESP_OK;
}
void nvs_release_iterator(nvs_iterator_t it) { delete it; }

using Blob = std::basic_string<uint8_t>;
template<typename T> int put(Store *s, const char *k, T v) {
  if (failKey == k) return ERROR;
  (*s)[k] = v;
  return ESP_OK;
}
int nvs_get_i32(Store *s, const char *k, int32_t *v) { *v = std::get<int32_t>(s->at(k)); return ESP_OK; }
int nvs_get_u8(Store *s, const char *k, uint8_t *v) { *v = std::get<uint8_t>(s->at(k)); return ESP_OK; }
int nvs_set_i32(Store *s, const char *k, int32_t v) { return put(s, k, v); }
int nvs_set_u8(Store *s, const char *k, uint8_t v) { return put(s, k, v); }
int nvs_get_str(Store *s, const char *k, char *buf, size_t *len) {
  auto &v = std::get<std::string>(s->at(k));
  *len = v.size() + 1;
  if (buf) memcpy(buf, v.c_str(), *len);
  return ESP_OK;
}
int nvs_set_str(Store *s, const char *k, const char *v) { return put(s, k, std::string(v)); }
int nvs_get_blob(Store *s, const char *k, void *buf, size_t *len) {
  auto &v = std::get<Blob>(s->at(k));
  *len = v.size();
  if (buf) memcpy(buf, v.data(), *len);
  return ESP_OK;
}
int nvs_set_blob(Store *s, const char *k, const void *v, size_t len) {
  return put(s, k, Blob(static_cast<const uint8_t *>(v), len));
}

#include "../firmware/config_migration.h"

int main() {
  Preferences prefs;
  const Store original = {{"ssid", "old"}, {"pass", ""}, {"bright", 12},
                          {"todo.0", "updated"}, {"podmg", uint8_t(1)}, {"wd.prog", Blob{1,0,2}}};
  oldData = original;
  newData = {{"ssid", "new"}, {"todo.0", "stale"}};
  for (bool *flag : {&failOpen, &failNext, &failCommit}) {
    *flag = true;
    assert(!cfgMigrateLegacy(prefs) && oldData == original);
    *flag = false;
  }
  failKey = "wd.prog";
  assert(!cfgMigrateLegacy(prefs) && oldData == original);
  failKey.clear();
  assert(cfgMigrateLegacy(prefs) && oldData.empty());
  Store expected = original;
  expected["ssid"] = "new";
  assert(newData == expected);
  assert(cfgMigrateLegacy(prefs) && newData == expected);
}
