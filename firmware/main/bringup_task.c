#include "bringup_task.h"

#include "board/i2c_bus.h"
#include "board/imu.h"
#include "board/touch.h"
#include "core/face_detector.h"
#include "core/tilt.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ui/bringup.h"

static const char *TAG = "bringup";

#define SAMPLE_PERIOD_MS 20 /* 50 Hz */
#define TASK_STACK 4096
#define TASK_PRIORITY 4
#define FACE_WINDOW_DEG 25.0f

static const tc_tilt_params_t TILT = {
    .sectors = TC_TILT_SECTORS,
    .threshold_deg = 15.0f,
    .dwell_ms = 500,
    .offset_deg = 0.0f,
    .mirror = false,
    .max_tilt_deg = 50.0f,
};

static uint32_t now_ms(void) {
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static void bringup_loop(void *arg) {
    (void)arg;
    tc_vec3_t accel;
    while (board_imu_read_accel(&accel) != ESP_OK) {
        vTaskDelay(pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
    }
    /* Temporary calibration: the first reading is the home face. */
    const tc_face_calib_t calib = {.gravity = {tc_vec3_normalize(accel)}, .count = 1};
    const tc_vec3_t home = calib.gravity[0];
    tc_tilt_state_t tilt = tc_tilt_state_initial();
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
        if (board_imu_read_accel(&accel) != ESP_OK) {
            continue;
        }
        const tc_tilt_result_t r = tc_tilt_step(tilt, &TILT, home, accel, now_ms());
        tilt = r.state;
        if (r.chosen >= 0) {
            ESP_LOGI(TAG, "sector %d chosen", r.chosen);
        }
        const int sector = (tilt.phase == TC_TILT_LEVEL) ? -1 : tilt.sector;
        const float angle = tc_tilt_screen_angle_deg(home, accel, &TILT);
        const int face = tc_face_nearest(&calib, accel, FACE_WINDOW_DEG);
        if (lvgl_port_lock(0)) {
            ui_bringup_update(accel, angle, sector, face);
            lvgl_port_unlock();
        }
    }
}

esp_err_t bringup_start(lv_display_t *disp) {
    i2c_master_bus_handle_t bus = NULL;
    lv_indev_t *touch = NULL;
    ESP_RETURN_ON_ERROR(board_i2c_init(&bus), TAG, "i2c");
    ESP_RETURN_ON_ERROR(board_imu_init(bus), TAG, "imu");
    if (board_touch_init(bus, disp, &touch) != ESP_OK) {
        ESP_LOGE(TAG, "touch init failed; continuing without touch");
    }
    if (!lvgl_port_lock(0)) {
        return ESP_ERR_TIMEOUT;
    }
    ui_bringup_show();
    lvgl_port_unlock();
    const BaseType_t ok = xTaskCreate(bringup_loop, "bringup", TASK_STACK, NULL, TASK_PRIORITY, NULL);
    return (ok == pdPASS) ? ESP_OK : ESP_ERR_NO_MEM;
}
