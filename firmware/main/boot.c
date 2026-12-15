#include "boot.h"

#include <string.h>

#include "board/button.h"
#include "board/calib_nvs.h"
#include "board/i2c_bus.h"
#include "board/imu.h"
#include "board/sha256.h"
#include "board/touch.h"
#include "config/config_store.h"
#include "esp_check.h"
#include "esp_littlefs.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "ui/calib_screen.h"

static const char *TAG = "boot";

#define CALIB_ATTEMPTS 3

extern const char default_json_start[] asm("_binary_default_config_json_start");
extern const char default_json_end[] asm("_binary_default_config_json_end");

static esp_err_t init_nvs(void) {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_RETURN_ON_ERROR(nvs_flash_erase(), TAG, "nvs erase");
        err = nvs_flash_init();
    }
    return err;
}

static esp_err_t mount_storage(void) {
    const esp_vfs_littlefs_conf_t conf = {
        .base_path = TC_STORAGE_ROOT,
        .partition_label = "storage",
        .format_if_mount_failed = true,
    };
    return esp_vfs_littlefs_register(&conf);
}

static esp_err_t init_drivers(lv_display_t *disp) {
    i2c_master_bus_handle_t bus = NULL;
    lv_indev_t *touch = NULL;
    ESP_RETURN_ON_ERROR(board_i2c_init(&bus), TAG, "i2c");
    ESP_RETURN_ON_ERROR(board_imu_init(bus), TAG, "imu");
    ESP_RETURN_ON_ERROR(board_button_init(), TAG, "button");
    if (board_touch_init(bus, disp, &touch) != ESP_OK) {
        ESP_LOGE(TAG, "touch init failed; continuing without touch");
    }
    return ESP_OK;
}

static tc_config_t *load_config(void) {
    tc_config_error_t err = {0};
    tc_config_t *cfg = tc_config_store_load_active(TC_STORAGE_ROOT, &err);
    if (cfg != NULL) {
        return cfg;
    }
    ESP_LOGW(TAG, "stored config unusable (%s: %s); using the built-in default", err.path, err.message);
    /* EMBED_TXTFILES appends a NUL that is not part of the JSON. */
    const size_t len = (size_t)(default_json_end - default_json_start) - 1;
    cfg = tc_config_parse(default_json_start, len, &err);
    if (cfg == NULL) {
        ESP_LOGE(TAG, "built-in default config invalid at %s: %s", err.path, err.message);
    }
    return cfg;
}

/* Maps NVS records onto the config's faces; *missing is the first face without one. */
static bool map_calibration(const tc_config_t *cfg, tc_face_calib_t *calib, size_t *missing) {
    tc_calib_record_t records[TC_MAX_FACES];
    size_t count = 0;
    if (calib_nvs_load(records, TC_MAX_FACES, &count) != ESP_OK) {
        count = 0;
    }
    char ids[TC_MAX_FACES][TC_FACE_ID_LEN];
    for (uint8_t i = 0; i < cfg->face_count; i++) {
        memcpy(ids[i], cfg->faces[i].id, TC_FACE_ID_LEN);
    }
    return tc_calib_map((const char(*)[TC_FACE_ID_LEN])ids, cfg->face_count, records, count, calib, missing);
}

void tc_boot_calibrate(tc_boot_t *b, size_t start_index) {
    size_t missing = start_index;
    for (int attempt = 0; attempt < CALIB_ATTEMPTS; attempt++) {
        ui_calib_run(b->cfg, missing);
        if (map_calibration(b->cfg, &b->calib, &missing)) {
            return;
        }
    }
    ESP_LOGE(TAG, "calibration incomplete after %d attempts", CALIB_ATTEMPTS);
}

esp_err_t tc_boot(lv_display_t *disp, tc_boot_t *out) {
    ESP_RETURN_ON_FALSE(out != NULL, ESP_ERR_INVALID_ARG, TAG, "out is NULL");
    ESP_RETURN_ON_ERROR(init_nvs(), TAG, "nvs");
    ESP_RETURN_ON_ERROR(mount_storage(), TAG, "littlefs");
    ESP_RETURN_ON_ERROR(init_drivers(disp), TAG, "drivers");
    out->cfg = load_config();
    ESP_RETURN_ON_FALSE(out->cfg != NULL, ESP_ERR_INVALID_STATE, TAG, "no usable config");
    out->assets = (tc_asset_store_t){
        .root = TC_STORAGE_ROOT,
        .max_asset_bytes = TC_ASSET_MAX_BYTES,
        .quota_bytes = TC_ASSET_DEFAULT_QUOTA_BYTES,
        .hash = board_sha256_hex,
    };
    size_t missing = 0;
    if (!map_calibration(out->cfg, &out->calib, &missing)) {
        tc_boot_calibrate(out, missing);
    }
    return ESP_OK;
}
