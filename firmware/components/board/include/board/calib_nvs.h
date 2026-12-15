#pragma once
/* Face calibration vectors in NVS (namespace tc_calib, key faces, one blob).
 * Calibration belongs to the device: a pushed config never overwrites it. */
#include <stddef.h>
#include "core/calib_map.h"
#include "esp_err.h"

/* Loads up to cap records. No stored calibration gives *count = 0 and ESP_OK. */
esp_err_t calib_nvs_load(tc_calib_record_t *out, size_t cap, size_t *count);
esp_err_t calib_nvs_save(const tc_calib_record_t *records, size_t count);
