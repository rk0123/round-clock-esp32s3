/**
 * 上游 storage 层的本地实现：NVS blob，一个对象一个键。
 *
 * 上游把每份状态写成 SD/FAT 上的文件；这里落到 NVS 的 "dango" 命名空间。
 * 键名取函数名去掉 storage_ 前缀后截到 15 字符（NVS 键长上限）。
 * 用 C 的 nvs_* 接口而不是 Preferences —— storage.h 是纯 C 头，C++ 实现会因为
 * linkage 不一致链接不上。
 */
#include <stdio.h>
#include <string.h>

#include "esp_err.h"
#include "nvs.h"
#include "nvs_flash.h"

#include "storage.h"

static nvs_handle_t s_handle;
static bool s_ready = false;

/* 存档放独立分区 nvs_data（512KB）。原来挤在 20KB 的默认 nvs 里：
 * save_pet_roster 是 1080B，要 136 个连续条目，碎片化之后 NVS 里最长的一段
 * 只有几十条 —— nvs_set_blob 直接返回 ESP_ERR_NVS_NOT_ENOUGH_SPACE，
 * 宠物状态从此写不进 flash，一断电就回档到上一次成功保存。
 * 分区表还是旧版（没有 nvs_data）时退回默认 nvs，保证仍能启动。 */
#define DG_PART          "nvs_data"
#define DG_PART_FALLBACK "nvs"

static void dgMigrateLegacy(void);

static void dgEnsure(void)
{
    if (s_ready) {
        return;
    }
    /* nvs_flash_init() 只初始化默认的 "nvs" 分区；自定义分区必须先单独 init，
     * 否则 nvs_open_from_partition 一律返回 ESP_ERR_NVS_PART_NOT_FOUND。 */
    if (nvs_flash_init_partition(DG_PART) == ESP_OK &&
        nvs_open_from_partition(DG_PART, "dango", NVS_READWRITE, &s_handle) == ESP_OK) {
        s_ready = true;
        size_t probe = 0;
        if (nvs_get_blob(s_handle, "save_pet_roster", NULL, &probe) != ESP_OK) {
            dgMigrateLegacy();
        }
        return;
    }
    printf("[NVS] %s unavailable, falling back to default nvs\n", DG_PART);
    if (nvs_open(DG_PART_FALLBACK, NVS_READWRITE, &s_handle) != ESP_OK) {
        return;
    }
    s_ready = true;
}

/* 把旧 nvs 分区里 dango 命名空间的全部键搬到 nvs_data。
 * 只搬 blob / u8 / str 三种（本机在用的就这三种）。搬完打 commit，
 * 之后旧分区那几份就躺着不管了，读完不再引用。 */
static void dgMigrateLegacy(void)
{
    static uint8_t buf[2048];
    nvs_handle_t old;
    if (nvs_open_from_partition(DG_PART_FALLBACK, "dango", NVS_READONLY, &old) != ESP_OK) {
        return;
    }
    nvs_iterator_t it = NULL;
    esp_err_t err = nvs_entry_find(DG_PART_FALLBACK, "dango", NVS_TYPE_ANY, &it);
    int moved = 0;
    int skipped = 0;
    while (err == ESP_OK) {
        nvs_entry_info_t info;
        nvs_entry_info(it, &info);
        if (info.type == NVS_TYPE_BLOB) {
            size_t len = sizeof(buf);
            if (nvs_get_blob(old, info.key, buf, &len) == ESP_OK) {
                /* 0 长度 = 当年 nvs_set_blob 写不进去留下的空壳，别搬。 */
                if (len == 0 || len > sizeof(buf)) {
                    skipped++;
                } else if (nvs_set_blob(s_handle, info.key, buf, len) == ESP_OK) {
                    moved++;
                } else {
                    skipped++;
                }
            }
        } else if (info.type == NVS_TYPE_U8) {
            uint8_t v = 0;
            if (nvs_get_u8(old, info.key, &v) == ESP_OK &&
                nvs_set_u8(s_handle, info.key, v) == ESP_OK) {
                moved++;
            }
        } else if (info.type == NVS_TYPE_STR) {
            size_t len = sizeof(buf);
            if (nvs_get_str(old, info.key, (char *)buf, &len) == ESP_OK &&
                nvs_set_str(s_handle, info.key, (const char *)buf) == ESP_OK) {
                moved++;
            }
        }
        err = nvs_entry_next(&it);
    }
    if (it) {
        nvs_release_iterator(it);
    }
    nvs_close(old);
    nvs_commit(s_handle);
    printf("[NVS] legacy -> nvs_data: %d keys moved, %d skipped\n", moved, skipped);
}

static esp_err_t dgBlobLoad(const char *key, void *dst, size_t size)
{
    dgEnsure();
    if (!s_ready) return ESP_ERR_NVS_NOT_INITIALIZED;
    size_t len = size;
    esp_err_t err = nvs_get_blob(s_handle, key, dst, &len);
    if (err != ESP_OK) return err;
    return len == size ? ESP_OK : ESP_ERR_NVS_INVALID_LENGTH;
}

static esp_err_t dgBlobSave(const char *key, const void *src, size_t size)
{
    dgEnsure();
    if (!s_ready) return ESP_ERR_NVS_NOT_INITIALIZED;
    esp_err_t err = nvs_set_blob(s_handle, key, src, size);
    if (err != ESP_OK) return err;
    return nvs_commit(s_handle);
}

static esp_err_t dgBlobDel(const char *key)
{
    dgEnsure();
    if (!s_ready) return ESP_ERR_NVS_NOT_INITIALIZED;
    esp_err_t err = nvs_erase_key(s_handle, key);
    nvs_commit(s_handle);
    return (err == ESP_ERR_NVS_NOT_FOUND) ? ESP_OK : err;
}

bool storage_sd_ready(void) { return true; }
bool storage_internal_ready(void) { return true; }
bool storage_ensure_sd(void) { return true; }

esp_err_t storage_init(void) { return ESP_OK; }
esp_err_t storage_load_pet(pet_state_t *pet) { return dgBlobLoad("save_pet", pet, sizeof(*pet)); }
esp_err_t storage_save_pet(const pet_state_t *pet) { return dgBlobSave("save_pet", pet, sizeof(*pet)); }
esp_err_t storage_save_pet_backup(const pet_state_t *pet) { return dgBlobSave("save_pet_backup", pet, sizeof(*pet)); }
esp_err_t storage_delete_pet(void) { return dgBlobDel("save_pet"); }
esp_err_t storage_load_pet_roster(pet_roster_t *roster) { return dgBlobLoad("save_pet_roster", roster, sizeof(*roster)); }
esp_err_t storage_save_pet_roster(const pet_roster_t *roster) { return dgBlobSave("save_pet_roster", roster, sizeof(*roster)); }
esp_err_t storage_save_pet_roster_backup(const pet_roster_t *roster) { return dgBlobSave("save_petros_bk", roster, sizeof(*roster)); }
esp_err_t storage_load_pet_roster_backup(pet_roster_t *roster) { return dgBlobLoad("save_petros_bk", roster, sizeof(*roster)); }
esp_err_t storage_delete_pet_roster(void) { return dgBlobDel("save_pet_roster"); }
esp_err_t storage_load_travel_roster(travel_roster_t *travels) { return dgBlobLoad("save_travel_ros", travels, sizeof(*travels)); }
esp_err_t storage_save_travel_roster(const travel_roster_t *travels) { return dgBlobSave("save_travel_ros", travels, sizeof(*travels)); }
esp_err_t storage_delete_travel_roster(void) { return dgBlobDel("save_travel_ros"); }
esp_err_t storage_load_travel_reports(travel_report_roster_t *reports) { return dgBlobLoad("save_travel_rep", reports, sizeof(*reports)); }
esp_err_t storage_save_travel_reports(const travel_report_roster_t *reports) { return dgBlobSave("save_travel_rep", reports, sizeof(*reports)); }
esp_err_t storage_delete_travel_reports(void) { return dgBlobDel("save_travel_rep"); }
esp_err_t storage_load_travel_daily_roster(travel_daily_roster_t *daily) { return dgBlobLoad("save_travel_dai", daily, sizeof(*daily)); }
esp_err_t storage_save_travel_daily_roster(const travel_daily_roster_t *daily) { return dgBlobSave("save_travel_dai", daily, sizeof(*daily)); }
esp_err_t storage_delete_travel_daily_roster(void) { return dgBlobDel("save_travel_dai"); }
esp_err_t storage_load_food_roster(pet_food_roster_t *foods) { return dgBlobLoad("save_food_roste", foods, sizeof(*foods)); }
esp_err_t storage_save_food_roster(const pet_food_roster_t *foods) { return dgBlobSave("save_food_roste", foods, sizeof(*foods)); }
esp_err_t storage_delete_food_roster(void) { return dgBlobDel("save_food_roste"); }
esp_err_t storage_load_bedding_roster(pet_bedding_roster_t *beddings) { return dgBlobLoad("save_bedding_ro", beddings, sizeof(*beddings)); }
esp_err_t storage_save_bedding_roster(const pet_bedding_roster_t *beddings) { return dgBlobSave("save_bedding_ro", beddings, sizeof(*beddings)); }
esp_err_t storage_delete_bedding_roster(void) { return dgBlobDel("save_bedding_ro"); }
esp_err_t storage_load_floor_decor_roster(pet_floor_decor_roster_t *floor_decor) { return dgBlobLoad("save_floor_deco", floor_decor, sizeof(*floor_decor)); }
esp_err_t storage_save_floor_decor_roster(const pet_floor_decor_roster_t *floor_decor) { return dgBlobSave("save_floor_deco", floor_decor, sizeof(*floor_decor)); }
esp_err_t storage_delete_floor_decor_roster(void) { return dgBlobDel("save_floor_deco"); }
esp_err_t storage_load_wall_decor_roster(pet_wall_decor_roster_t *wall_decor) { return dgBlobLoad("save_wall_decor", wall_decor, sizeof(*wall_decor)); }
esp_err_t storage_save_wall_decor_roster(const pet_wall_decor_roster_t *wall_decor) { return dgBlobSave("save_wall_decor", wall_decor, sizeof(*wall_decor)); }
esp_err_t storage_delete_wall_decor_roster(void) { return dgBlobDel("save_wall_decor"); }
esp_err_t storage_load_work_roster(work_roster_t *works) { return dgBlobLoad("save_work_roste", works, sizeof(*works)); }
esp_err_t storage_save_work_roster(const work_roster_t *works) { return dgBlobSave("save_work_roste", works, sizeof(*works)); }
esp_err_t storage_delete_work_roster(void) { return dgBlobDel("save_work_roste"); }
esp_err_t storage_load_farm(farm_state_t *farm) { return dgBlobLoad("save_farm", farm, sizeof(*farm)); }
esp_err_t storage_save_farm(const farm_state_t *farm) { return dgBlobSave("save_farm", farm, sizeof(*farm)); }
esp_err_t storage_delete_farm(void) { return dgBlobDel("save_farm"); }
esp_err_t storage_load_weapon_state(weapon_state_t *state) { return dgBlobLoad("save_weapon_sta", state, sizeof(*state)); }
esp_err_t storage_save_weapon_state(const weapon_state_t *state) { return dgBlobSave("save_weapon_sta", state, sizeof(*state)); }
esp_err_t storage_delete_weapon_state(void) { return dgBlobDel("save_weapon_sta"); }
esp_err_t storage_load_settings(app_settings_t *settings) { return dgBlobLoad("save_settings", settings, sizeof(*settings)); }
esp_err_t storage_save_settings(const app_settings_t *settings) { return dgBlobSave("save_settings", settings, sizeof(*settings)); }
esp_err_t storage_load_player_activity(player_activity_state_t *activity) { return dgBlobLoad("save_player_act", activity, sizeof(*activity)); }
esp_err_t storage_save_player_activity(const player_activity_state_t *activity) { return dgBlobSave("save_player_act", activity, sizeof(*activity)); }
esp_err_t storage_delete_player_activity(void) { return dgBlobDel("save_player_act"); }
esp_err_t storage_load_divination(divination_state_t *state) { return dgBlobLoad("save_divination", state, sizeof(*state)); }
esp_err_t storage_save_divination(const divination_state_t *state) { return dgBlobSave("save_divination", state, sizeof(*state)); }
esp_err_t storage_delete_divination(void) { return dgBlobDel("save_divination"); }
esp_err_t storage_load_social(social_state_t *state) { return dgBlobLoad("save_social", state, sizeof(*state)); }
esp_err_t storage_save_social(const social_state_t *state) { return dgBlobSave("save_social", state, sizeof(*state)); }
esp_err_t storage_delete_social(void) { return dgBlobDel("save_social"); }
esp_err_t storage_load_clock_epoch(uint32_t *epoch) { return dgBlobLoad("save_clock_epoc", epoch, sizeof(*epoch)); }
esp_err_t storage_save_clock_epoch(uint32_t epoch) { return dgBlobSave("save_clock_epoc", &epoch, sizeof(epoch)); }

/* 验收用：直接把一段裸字节写成某个键（存档抢救用）。
 * 正常流程不会调，只在从 flash dump 里手工拼回旧存档时用。 */
esp_err_t storage_debug_put(const char *key, const void *src, size_t len)
{
    return dgBlobSave(key, src, len);
}

/* 验收用：打印 dango 命名空间里每个键的长度 + 分区剩余条目。
 * NVS 满了 nvs_set_blob 会直接返回 ESP_ERR_NVS_NOT_ENOUGH_SPACE —— 那才是
 * "断电重启变回蛋"的真因，所以这里把余量算给人看。 */
void storage_nvs_report(void)
{
    dgEnsure();
    if (!s_ready) {
        printf("[NVS] handle not ready\n");
        return;
    }
    nvs_stats_t st;
    if (nvs_get_stats(DG_PART, &st) != ESP_OK) {
        nvs_get_stats(NULL, &st);
    }
    printf("[NVS] used=%u free=%u total=%u ns=%u\n",
           (unsigned)st.used_entries, (unsigned)st.free_entries,
           (unsigned)st.total_entries, (unsigned)st.namespace_count);
    nvs_iterator_t it = NULL;
    esp_err_t err = nvs_entry_find(DG_PART, "dango", NVS_TYPE_ANY, &it);
    if (err != ESP_OK) {
        err = nvs_entry_find(DG_PART_FALLBACK, "dango", NVS_TYPE_ANY, &it);
    }
    while (err == ESP_OK) {
        nvs_entry_info_t info;
        nvs_entry_info(it, &info);
        size_t len = 0;
        nvs_get_blob(s_handle, info.key, NULL, &len);
        printf("[NVS]   %-16s type=0x%02X len=%u\n", info.key,
               (unsigned)info.type, (unsigned)len);
        err = nvs_entry_next(&it);
    }
    if (it) nvs_release_iterator(it);
}
