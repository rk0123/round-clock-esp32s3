/**
 * 上游 storage 层的本地实现：NVS blob，一个对象一个键。
 *
 * 上游把每份状态写成 SD/FAT 上的文件；这里落到 NVS 的 "dango" 命名空间。
 * 键名取函数名去掉 storage_ 前缀后截到 15 字符（NVS 键长上限）。
 * 用 C 的 nvs_* 接口而不是 Preferences —— storage.h 是纯 C 头，C++ 实现会因为
 * linkage 不一致链接不上。
 */
#include <string.h>

#include "esp_err.h"
#include "nvs.h"

#include "storage.h"

static nvs_handle_t s_handle;
static bool s_ready = false;

static void dgEnsure(void)
{
    if (!s_ready) {
        if (nvs_open("dango", NVS_READWRITE, &s_handle) == ESP_OK) {
            s_ready = true;
        }
    }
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
esp_err_t storage_load_pet(pet_state_t *pet) { return dgBlobLoad("load_pet", pet, sizeof(*pet)); }
esp_err_t storage_save_pet(const pet_state_t *pet) { return dgBlobSave("save_pet", pet, sizeof(*pet)); }
esp_err_t storage_save_pet_backup(const pet_state_t *pet) { return dgBlobSave("save_pet_backup", pet, sizeof(*pet)); }
esp_err_t storage_delete_pet(void) { return dgBlobDel("delete_pet"); }
esp_err_t storage_load_pet_roster(pet_roster_t *roster) { return dgBlobLoad("load_pet_roster", roster, sizeof(*roster)); }
esp_err_t storage_save_pet_roster(const pet_roster_t *roster) { return dgBlobSave("save_pet_roster", roster, sizeof(*roster)); }
esp_err_t storage_save_pet_roster_backup(const pet_roster_t *roster) { return dgBlobSave("save_pet_roster", roster, sizeof(*roster)); }
esp_err_t storage_delete_pet_roster(void) { return dgBlobDel("delete_pet_rost"); }
esp_err_t storage_load_travel_roster(travel_roster_t *travels) { return dgBlobLoad("load_travel_ros", travels, sizeof(*travels)); }
esp_err_t storage_save_travel_roster(const travel_roster_t *travels) { return dgBlobSave("save_travel_ros", travels, sizeof(*travels)); }
esp_err_t storage_delete_travel_roster(void) { return dgBlobDel("delete_travel_r"); }
esp_err_t storage_load_travel_reports(travel_report_roster_t *reports) { return dgBlobLoad("load_travel_rep", reports, sizeof(*reports)); }
esp_err_t storage_save_travel_reports(const travel_report_roster_t *reports) { return dgBlobSave("save_travel_rep", reports, sizeof(*reports)); }
esp_err_t storage_delete_travel_reports(void) { return dgBlobDel("delete_travel_r"); }
esp_err_t storage_load_travel_daily_roster(travel_daily_roster_t *daily) { return dgBlobLoad("load_travel_dai", daily, sizeof(*daily)); }
esp_err_t storage_save_travel_daily_roster(const travel_daily_roster_t *daily) { return dgBlobSave("save_travel_dai", daily, sizeof(*daily)); }
esp_err_t storage_delete_travel_daily_roster(void) { return dgBlobDel("delete_travel_d"); }
esp_err_t storage_load_food_roster(pet_food_roster_t *foods) { return dgBlobLoad("load_food_roste", foods, sizeof(*foods)); }
esp_err_t storage_save_food_roster(const pet_food_roster_t *foods) { return dgBlobSave("save_food_roste", foods, sizeof(*foods)); }
esp_err_t storage_delete_food_roster(void) { return dgBlobDel("delete_food_ros"); }
esp_err_t storage_load_bedding_roster(pet_bedding_roster_t *beddings) { return dgBlobLoad("load_bedding_ro", beddings, sizeof(*beddings)); }
esp_err_t storage_save_bedding_roster(const pet_bedding_roster_t *beddings) { return dgBlobSave("save_bedding_ro", beddings, sizeof(*beddings)); }
esp_err_t storage_delete_bedding_roster(void) { return dgBlobDel("delete_bedding_"); }
esp_err_t storage_load_floor_decor_roster(pet_floor_decor_roster_t *floor_decor) { return dgBlobLoad("load_floor_deco", floor_decor, sizeof(*floor_decor)); }
esp_err_t storage_save_floor_decor_roster(const pet_floor_decor_roster_t *floor_decor) { return dgBlobSave("save_floor_deco", floor_decor, sizeof(*floor_decor)); }
esp_err_t storage_delete_floor_decor_roster(void) { return dgBlobDel("delete_floor_de"); }
esp_err_t storage_load_wall_decor_roster(pet_wall_decor_roster_t *wall_decor) { return dgBlobLoad("load_wall_decor", wall_decor, sizeof(*wall_decor)); }
esp_err_t storage_save_wall_decor_roster(const pet_wall_decor_roster_t *wall_decor) { return dgBlobSave("save_wall_decor", wall_decor, sizeof(*wall_decor)); }
esp_err_t storage_delete_wall_decor_roster(void) { return dgBlobDel("delete_wall_dec"); }
esp_err_t storage_load_work_roster(work_roster_t *works) { return dgBlobLoad("load_work_roste", works, sizeof(*works)); }
esp_err_t storage_save_work_roster(const work_roster_t *works) { return dgBlobSave("save_work_roste", works, sizeof(*works)); }
esp_err_t storage_delete_work_roster(void) { return dgBlobDel("delete_work_ros"); }
esp_err_t storage_load_farm(farm_state_t *farm) { return dgBlobLoad("load_farm", farm, sizeof(*farm)); }
esp_err_t storage_save_farm(const farm_state_t *farm) { return dgBlobSave("save_farm", farm, sizeof(*farm)); }
esp_err_t storage_delete_farm(void) { return dgBlobDel("delete_farm"); }
esp_err_t storage_load_weapon_state(weapon_state_t *state) { return dgBlobLoad("load_weapon_sta", state, sizeof(*state)); }
esp_err_t storage_save_weapon_state(const weapon_state_t *state) { return dgBlobSave("save_weapon_sta", state, sizeof(*state)); }
esp_err_t storage_delete_weapon_state(void) { return dgBlobDel("delete_weapon_s"); }
esp_err_t storage_load_settings(app_settings_t *settings) { return dgBlobLoad("load_settings", settings, sizeof(*settings)); }
esp_err_t storage_save_settings(const app_settings_t *settings) { return dgBlobSave("save_settings", settings, sizeof(*settings)); }
esp_err_t storage_load_player_activity(player_activity_state_t *activity) { return dgBlobLoad("load_player_act", activity, sizeof(*activity)); }
esp_err_t storage_save_player_activity(const player_activity_state_t *activity) { return dgBlobSave("save_player_act", activity, sizeof(*activity)); }
esp_err_t storage_delete_player_activity(void) { return dgBlobDel("delete_player_a"); }
esp_err_t storage_load_divination(divination_state_t *state) { return dgBlobLoad("load_divination", state, sizeof(*state)); }
esp_err_t storage_save_divination(const divination_state_t *state) { return dgBlobSave("save_divination", state, sizeof(*state)); }
esp_err_t storage_delete_divination(void) { return dgBlobDel("delete_divinati"); }
esp_err_t storage_load_social(social_state_t *state) { return dgBlobLoad("load_social", state, sizeof(*state)); }
esp_err_t storage_save_social(const social_state_t *state) { return dgBlobSave("save_social", state, sizeof(*state)); }
esp_err_t storage_delete_social(void) { return dgBlobDel("delete_social"); }
esp_err_t storage_load_clock_epoch(uint32_t *epoch) { return dgBlobLoad("load_clock_epoc", epoch, sizeof(*epoch)); }
esp_err_t storage_save_clock_epoch(uint32_t epoch) { return dgBlobSave("save_clock_epoc", &epoch, sizeof(epoch)); }
