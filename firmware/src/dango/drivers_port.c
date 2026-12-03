/**
 * 上游 driver 层的最小实现（没有对应硬件的部分）。
 *
 * 本机的显示、触摸、按键、电池由主固件负责，所以这里只补 UI/APP 层会调到的
 * 那些"平台服务"：时间、文件服务、社交、截图、传感器。能给出真值的就给真值
 * （时间走系统 RTC），其余返回"不可用"，上游代码本身都有降级分支。
 */
#include <Arduino.h>
#include <string.h>
#include <time.h>

#include "barometer_service.h"
#include "battery_guard.h"
#include "file_server.h"
#include "imu_service.h"
#include "pet_snapshot.h"
#include "rtc_clock.h"
#include "screenshot.h"
#include "social_service.h"
#include "power.h"
#include "time_service.h"

/* ---------------------------------------------------------------- 时间 */
esp_err_t time_service_init(void) { return ESP_OK; }
void time_service_tick(void) {}
esp_err_t time_service_auto_start(void) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t time_service_request_time_sync(void) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t time_service_acquire_file_share(void) { return ESP_ERR_NOT_SUPPORTED; }
void time_service_release_file_share(void) {}
esp_err_t time_service_acquire_social_radio(void) { return ESP_ERR_NOT_SUPPORTED; }
void time_service_release_social_radio(void) {}
void time_service_stop_all(void) {}
esp_err_t time_service_start_portal(void) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t time_service_stop_portal(void) { return ESP_ERR_NOT_SUPPORTED; }
bool time_service_portal_active(void) { return false; }
const char *time_service_portal_ssid(void) { return ""; }
const char *time_service_portal_password(void) { return ""; }
bool time_service_station_connected(void) { return false; }
bool time_service_get_file_share_ip(char *ip, size_t size)
{
    if (ip != NULL && size > 0) ip[0] = '\0';
    return false;
}
bool time_service_has_credentials(void) { return false; }

time_service_state_t time_service_get_state(void)
{
    return (time_service_state_t)0;
}

bool time_service_get_local_tm(struct tm *out)
{
    if (out == NULL) return false;
    time_t now = time(NULL);
    localtime_r(&now, out);
    return true;
}

bool time_service_get_epoch(time_t *out)
{
    if (out == NULL) return false;
    *out = time(NULL);
    return true;
}

/* ---------------------------------------------------------------- RTC */
esp_err_t rtc_clock_init(void) { return ESP_OK; }
bool rtc_clock_available(void) { return true; }
bool rtc_clock_restore_system_time(void) { return true; }

esp_err_t rtc_clock_read_epoch(time_t *epoch)
{
    if (epoch == NULL) return ESP_ERR_INVALID_ARG;
    *epoch = time(NULL);
    return ESP_OK;
}

esp_err_t rtc_clock_store_epoch(time_t epoch) { (void)epoch; return ESP_OK; }

esp_err_t rtc_clock_read_temperature_millicelsius(int16_t *temperature)
{
    if (temperature == NULL) return ESP_ERR_INVALID_ARG;
    *temperature = 25000;
    return ESP_OK;
}

/* ---------------------------------------------------------------- 文件服务 / 社交 / 截图 */
esp_err_t file_server_start(void) { return ESP_ERR_NOT_SUPPORTED; }
void file_server_stop(void) {}
bool file_server_active(void) { return false; }
bool file_server_url(char *url, size_t size)
{
    if (url != NULL && size > 0) url[0] = '\0';
    return false;
}
const char *file_server_hotspot_ssid(void) { return "Dango-Boy"; }

esp_err_t social_service_start(void) { return ESP_ERR_NOT_SUPPORTED; }
void social_service_stop(void) {}
bool social_service_active(void) { return false; }
bool social_service_get_mac(uint8_t mac[6])
{
    if (mac != NULL) memset(mac, 0, 6);
    return false;
}
uint32_t social_service_device_id(void) { return 0; }
esp_err_t social_service_send(const uint8_t destination[6],
                              const social_packet_t *packet)
{
    (void)destination; (void)packet;
    return ESP_ERR_NOT_SUPPORTED;
}
bool social_service_receive(social_service_event_t *event)
{
    (void)event;
    return false;
}
void social_service_keepalive_radio(void) {}

esp_err_t screenshot_save(char *path, size_t path_size,
                          screenshot_captured_cb_t captured_cb,
                          void *captured_context)
{
    (void)path_size; (void)captured_cb; (void)captured_context;
    if (path != NULL) path[0] = '\0';
    return ESP_ERR_NOT_SUPPORTED;
}

/* ---------------------------------------------------------------- 快照 / 传感器 */
esp_err_t pet_snapshot_save_to_sd(const pet_snapshot_data_t *snapshot)
{
    (void)snapshot;
    return ESP_ERR_NOT_SUPPORTED;
}
esp_err_t pet_snapshot_load_from_sd(pet_snapshot_data_t *snapshot)
{
    (void)snapshot;
    return ESP_ERR_NOT_FOUND;
}
esp_err_t pet_snapshot_apply_to_nvs(const pet_snapshot_data_t *snapshot)
{
    (void)snapshot;
    return ESP_ERR_NOT_SUPPORTED;
}
bool pet_snapshot_data_valid(const pet_snapshot_data_t *snapshot)
{
    (void)snapshot;
    return false;
}

bool barometer_service_init(void) { return false; }
void barometer_service_update(uint32_t now_ms) { (void)now_ms; }
const barometer_reading_t *barometer_service_current(void) { return NULL; }

bool imu_service_init(void) { return false; }
bool imu_service_available(void) { return false; }
bool imu_service_take_event(imu_event_t *event) { (void)event; return false; }
void imu_service_set_shake_context(bool active) { (void)active; }
void imu_service_enter_sleep(void) {}

void battery_guard_reset(void) {}
uint8_t battery_guard_note_low_warning(uint8_t percent) { (void)percent; return 0; }
bool battery_guard_shutdown_due(void) { return false; }

/* ---------------------------------------------------------------- 电源 */
/* 真正的深睡由主固件决定（要处理背光、功放、SD），这里只保证不返回。 */
esp_sleep_wakeup_cause_t power_wakeup_cause(void) { return ESP_SLEEP_WAKEUP_UNDEFINED; }
void power_enter_deep_sleep(void) { while (true) { delay(1000); } }
void power_enter_maintenance_sleep(void) { while (true) { delay(1000); } }
void power_software_off(void) { while (true) { delay(1000); } }
