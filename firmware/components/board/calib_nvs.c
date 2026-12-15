#include "board/calib_nvs.h"

#include "core/face_detector.h"
#include "esp_check.h"
#include "nvs.h"

static const char *TAG = "calib_nvs";

#define NVS_NAMESPACE "tc_calib"
#define NVS_KEY "faces"

esp_err_t calib_nvs_load(tc_calib_record_t *out, size_t cap, size_t *count) {
    ESP_RETURN_ON_FALSE(out != NULL && count != NULL, ESP_ERR_INVALID_ARG, TAG, "bad arguments");
    *count = 0;
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &h);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        return ESP_OK; /* never calibrated */
    }
    ESP_RETURN_ON_ERROR(err, TAG, "open");
    size_t bytes = 0;
    err = nvs_get_blob(h, NVS_KEY, NULL, &bytes);
    if (err == ESP_OK && (bytes % sizeof *out != 0 || bytes / sizeof *out > cap)) {
        err = ESP_ERR_INVALID_SIZE;
    }
    if (err == ESP_OK) {
        err = nvs_get_blob(h, NVS_KEY, out, &bytes);
    }
    nvs_close(h);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        return ESP_OK;
    }
    ESP_RETURN_ON_ERROR(err, TAG, "read blob");
    *count = bytes / sizeof *out;
    return ESP_OK;
}

esp_err_t calib_nvs_save(const tc_calib_record_t *records, size_t count) {
    ESP_RETURN_ON_FALSE(records != NULL && count <= TC_MAX_FACES, ESP_ERR_INVALID_ARG, TAG, "bad arguments");
    nvs_handle_t h;
    ESP_RETURN_ON_ERROR(nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h), TAG, "open");
    esp_err_t err = nvs_set_blob(h, NVS_KEY, records, count * sizeof *records);
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    return err;
}
