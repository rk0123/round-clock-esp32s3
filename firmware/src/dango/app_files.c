#include "app_internal.h"

#include <time.h>

#include "display.h"
#include "esp_heap_caps.h"
#include "i18n.h"
#include "pet_snapshot.h"
#include "screenshot.h"
#include "time_service.h"
#include "ui.h"

static void show_screenshot_progress(void *context)
{
    (void)context;
    ui_draw_toast(i18n_text(I18N_SCREENSHOTTING));
    display_present();
}

esp_err_t app_save_sd_snapshot(void)
{
    pet_snapshot_data_t *snapshot =
        heap_caps_calloc(1, sizeof(*snapshot),
                         MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (snapshot == NULL) {
        snapshot = heap_caps_calloc(1, sizeof(*snapshot), MALLOC_CAP_8BIT);
    }
    if (snapshot == NULL) {
        return ESP_ERR_NO_MEM;
    }
    *snapshot = (pet_snapshot_data_t){
        .roster = g_app.roster,
        .travels = g_app.travels,
        .travel_reports = g_app.travel_reports,
        .works = g_app.works,
        .foods = g_app.foods,
        .beddings = g_app.beddings,
        .floor_decor = g_app.floor_decor,
        .wall_decor = g_app.wall_decor,
        .farm = g_app.farm,
        .activity = g_app.activity,
        .social = g_app.social,
        .settings = g_app.settings,
    };
    app_divination_copy_persistent(&snapshot->divination);
    time_t epoch;
    if (time_service_get_epoch(&epoch) && epoch >= 1700000000) {
        snapshot->clock_epoch = (uint32_t)epoch;
    }
    esp_err_t err = pet_snapshot_save_to_sd(snapshot);
    heap_caps_free(snapshot);
    return err;
}

esp_err_t app_restore_sd_snapshot(void)
{
    pet_snapshot_data_t *snapshot =
        heap_caps_calloc(1, sizeof(*snapshot),
                         MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (snapshot == NULL) {
        snapshot = heap_caps_calloc(1, sizeof(*snapshot), MALLOC_CAP_8BIT);
    }
    if (snapshot == NULL) {
        return ESP_ERR_NO_MEM;
    }
    esp_err_t err = pet_snapshot_load_from_sd(snapshot);
    if (err == ESP_OK) {
        err = pet_snapshot_apply_to_nvs(snapshot);
    }
    heap_caps_free(snapshot);
    return err;
}

esp_err_t app_capture_screenshot(char *path, size_t size)
{
    return screenshot_save(path, size, show_screenshot_progress, NULL);
}
