#include "ui/calib_screen.h"

#include <string.h>

#include "board/calib_nvs.h"
#include "board/imu.h"
#include "core/calib_map.h"
#include "core/still.h"
#include "core/vec3.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ui/screen_manager.h"

static const char *TAG = "calib";

#define SAMPLE_PERIOD_MS 20 /* 50 Hz */
#define STILL_SAMPLES 50    /* 1 s */
#define STILL_MAX_DEV_G 0.03f
#define MOVED_OFF_DEG 40.0f /* dodecahedron faces are 63.4 deg apart */
#define FLASH_MS 200

static lv_obj_t *s_screen;
static lv_obj_t *s_title;
static lv_obj_t *s_progress;

static void show_screen(void) {
    if (!lvgl_port_lock(0)) {
        return;
    }
    tc_ui_clear(); /* destroy the shown config screen through its owner */
    s_screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s_screen, lv_color_black(), 0);
    s_title = lv_label_create(s_screen);
    lv_obj_set_style_text_color(s_title, lv_color_white(), 0);
    lv_obj_set_style_text_font(s_title, &lv_font_montserrat_20, 0);
    lv_obj_align(s_title, LV_ALIGN_CENTER, 0, -12);
    s_progress = lv_label_create(s_screen);
    lv_obj_set_style_text_color(s_progress, lv_color_hex(0x9A9A9A), 0);
    lv_obj_align(s_progress, LV_ALIGN_CENTER, 0, 20);
    lv_screen_load(s_screen); /* no auto-delete: the blank screen is not ours */
    lvgl_port_unlock();
}

static void delete_screen(void) {
    if (!lvgl_port_lock(0)) {
        return;
    }
    tc_ui_clear(); /* loads the blank screen, so s_screen is no longer active */
    lv_obj_delete(s_screen);
    s_screen = s_title = s_progress = NULL;
    lvgl_port_unlock();
}

static void show_face(const tc_config_t *cfg, size_t i) {
    if (lvgl_port_lock(0)) {
        lv_label_set_text_fmt(s_title, "Next: face %s", cfg->faces[i].label[0] ? cfg->faces[i].label : cfg->faces[i].id);
        lv_label_set_text_fmt(s_progress, "%u / %u", (unsigned)(i + 1), (unsigned)cfg->face_count);
        lvgl_port_unlock();
    }
}

static void flash(void) {
    const lv_color_t colors[2] = {lv_color_white(), lv_color_black()};
    for (int i = 0; i < 2; i++) {
        if (lvgl_port_lock(0)) {
            lv_obj_set_style_bg_color(s_screen, colors[i], 0);
            lvgl_port_unlock();
        }
        if (i == 0) {
            vTaskDelay(pdMS_TO_TICKS(FLASH_MS));
        }
    }
}

static tc_vec3_t read_accel(void) {
    tc_vec3_t a = {0};
    while (board_imu_read_accel(&a) != ESP_OK) {
        vTaskDelay(pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
    }
    return a;
}

/* Waits until gravity is MOVED_OFF_DEG away from `previous` (skipped when NULL). */
static void wait_moved_off(const tc_vec3_t *previous) {
    while (previous != NULL && tc_vec3_angle_deg(*previous, read_accel()) < MOVED_OFF_DEG) {
        vTaskDelay(pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
    }
}

/* Returns the mean of the first 1 s window in which the device stays still. */
static tc_vec3_t wait_still(void) {
    tc_vec3_t window[STILL_SAMPLES];
    size_t filled = 0;
    size_t next = 0;
    tc_vec3_t mean;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
        window[next] = read_accel();
        next = (next + 1) % STILL_SAMPLES;
        filled = (filled < STILL_SAMPLES) ? filled + 1 : filled;
        if (filled == STILL_SAMPLES && tc_still_mean(window, STILL_SAMPLES, STILL_MAX_DEV_G, &mean)) {
            return mean;
        }
    }
}

static const tc_vec3_t *find(const tc_calib_record_t *records, size_t count, const char *id) {
    for (size_t i = 0; i < count; i++) {
        if (strncmp(records[i].id, id, TC_FACE_ID_LEN) == 0) {
            return &records[i].gravity;
        }
    }
    return NULL;
}

void ui_calib_run(const tc_config_t *cfg, size_t start_index) {
    tc_calib_record_t records[TC_MAX_FACES];
    size_t count = 0;
    if (calib_nvs_load(records, TC_MAX_FACES, &count) != ESP_OK) {
        count = 0;
    }
    char ids[TC_MAX_FACES][TC_FACE_ID_LEN];
    for (uint8_t i = 0; i < cfg->face_count; i++) {
        memcpy(ids[i], cfg->faces[i].id, TC_FACE_ID_LEN);
    }
    show_screen();
    for (size_t i = start_index; i < cfg->face_count; i++) {
        show_face(cfg, i);
        const tc_vec3_t *prev = (i > 0) ? find(records, count, cfg->faces[i - 1].id) : NULL;
        tc_vec3_t prev_copy;
        if (prev != NULL) {
            prev_copy = *prev;
        }
        wait_moved_off(prev != NULL ? &prev_copy : NULL);
        const tc_vec3_t g = tc_vec3_normalize(wait_still());
        const size_t before = count;
        count = tc_calib_merge(records, count, ids, cfg->face_count, cfg->faces[i].id, g);
        if (count < before) {
            ESP_LOGI(TAG, "dropped %u calibration record(s) for faces not in this config", (unsigned)(before - count));
        }
        if (calib_nvs_save(records, count) != ESP_OK) {
            ESP_LOGE(TAG, "saving calibration failed after face %s", cfg->faces[i].id);
        }
        ESP_LOGI(TAG, "face %s = (%.2f, %.2f, %.2f)", cfg->faces[i].id, (double)g.x, (double)g.y, (double)g.z);
        flash();
    }
    delete_screen();
}
