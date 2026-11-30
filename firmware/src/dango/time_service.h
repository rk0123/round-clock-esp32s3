#pragma once

#include <stdbool.h>
#include <time.h>

#include "esp_err.h"

typedef enum {
    TIME_SERVICE_DISABLED = 0,
    TIME_SERVICE_OFFLINE,
    TIME_SERVICE_CONNECTING,
    TIME_SERVICE_SYNCED,
    TIME_SERVICE_PORTAL,
    TIME_SERVICE_SOCIAL,
} time_service_state_t;

esp_err_t time_service_init(void);
void time_service_tick(void);
esp_err_t time_service_auto_start(void);
esp_err_t time_service_request_time_sync(void);
esp_err_t time_service_acquire_file_share(void);
void time_service_release_file_share(void);
esp_err_t time_service_acquire_social_radio(void);
void time_service_release_social_radio(void);
void time_service_stop_all(void);
esp_err_t time_service_start_portal(void);
esp_err_t time_service_stop_portal(void);
bool time_service_portal_active(void);
time_service_state_t time_service_get_state(void);
bool time_service_get_local_tm(struct tm *out);
bool time_service_get_epoch(time_t *out);
const char *time_service_portal_ssid(void);
const char *time_service_portal_password(void);
bool time_service_station_connected(void);
bool time_service_get_file_share_ip(char *ip, size_t size);
bool time_service_has_credentials(void);
