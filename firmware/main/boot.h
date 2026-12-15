#pragma once
/* Everything the engine needs, set up once at boot. */
#include "assets/asset_store.h"
#include "config/config_model.h"
#include "core/face_detector.h"
#include "esp_err.h"
#include "lvgl.h"

#define TC_STORAGE_ROOT "/storage"

typedef struct {
    tc_config_t *cfg;
    tc_asset_store_t assets;
    tc_face_calib_t calib;
} tc_boot_t;

/* NVS, LittleFS, drivers, config (stored or embedded default) and calibration,
 * running the calibration flow when a face is missing. */
esp_err_t tc_boot(lv_display_t *disp, tc_boot_t *out);
/* Runs the calibration flow from start_index and reloads out->calib. */
void tc_boot_calibrate(tc_boot_t *b, size_t start_index);
