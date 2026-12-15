#include "engine.h"

#include "board/button.h"
#include "board/imu.h"
#include "core/face_view.h"
#include "core/tilt.h"
#include "engine_values.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ui/screen_manager.h"

static const char *TAG = "engine";

#define LOOP_PERIOD_MS 20 /* 50 Hz */
#define REFRESH_PERIOD_MS 1000
#define RECALIBRATE_HOLD_MS 3000
#define TASK_STACK 8192
#define TASK_PRIORITY 4

typedef struct {
    tc_boot_t *b;
    tc_tilt_params_t tilt;
    tc_face_state_t face;
    tc_tilt_state_t tilt_state;
    tc_values_t values;
    int armed_face;
    uint32_t armed_since_ms;
    int highlighted;
    uint32_t last_refresh_ms;
    uint32_t boot_down_since_ms;
    bool boot_down;
} engine_t;

static engine_t s_engine;

static uint32_t now_ms(void) {
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static tc_vec3_t home_gravity(const engine_t *e) {
    return e->b->calib.gravity[e->b->cfg->home_face];
}

/* Shows a screen and refreshes its labels at once. */
static void show(engine_t *e, tc_screen_id_t id, float rotation_deg) {
    if (lvgl_port_lock(0)) {
        tc_ui_show(id, e->b->cfg, &e->b->assets, rotation_deg);
        tc_ui_refresh(tc_values_get, &e->values);
        lvgl_port_unlock();
    }
    e->highlighted = -1;
    e->last_refresh_ms = now_ms();
}

static void on_face_changed(engine_t *e, int face, uint32_t now) {
    const tc_config_t *cfg = e->b->cfg;
    e->values.face = face;
    e->armed_face = -1;
    if (face == cfg->home_face) {
        e->values.preset = -1;
        e->tilt_state = tc_tilt_state_initial();
        show(e, TC_SCREEN_IDLE, 0.0f);
        return;
    }
    if (face >= 0 && cfg->faces[face].action.type != TC_ACTION_NONE) {
        e->armed_face = face;
        e->armed_since_ms = now;
    }
}

static void check_arming(engine_t *e, uint32_t now) {
    if (e->armed_face < 0 || now - e->armed_since_ms < e->b->cfg->input.arming_ms) {
        return;
    }
    const int face = e->armed_face;
    e->armed_face = -1;
    const tc_face_view_t view =
        tc_face_view(home_gravity(e), e->b->calib.gravity[face], &e->tilt, TC_FACE_VISIBLE_MAX_DEG);
    if (!view.screen_visible) {
        return; /* nobody can see the screen from this face */
    }
    e->values.preset = face;
    show(e, TC_SCREEN_PRESET, view.rotation_deg);
}

static void step_tilt(engine_t *e, tc_vec3_t accel, uint32_t now) {
    const tc_tilt_result_t r = tc_tilt_step(e->tilt_state, &e->tilt, home_gravity(e), accel, now);
    e->tilt_state = r.state;
    if (r.chosen >= 0) {
        ESP_LOGI(TAG, "sector chosen %d", r.chosen);
    }
    const int sector = (r.state.phase == TC_TILT_LEVEL) ? -1 : r.state.sector;
    if (sector != e->highlighted && lvgl_port_lock(0)) {
        tc_ui_highlight(sector);
        lvgl_port_unlock();
        e->highlighted = sector;
    }
}

/* BOOT held RECALIBRATE_HOLD_MS on the home face re-runs calibration. */
static void check_recalibrate(engine_t *e, uint32_t now) {
    const bool down = board_boot_pressed();
    if (down && !e->boot_down) {
        e->boot_down_since_ms = now;
    }
    e->boot_down = down;
    if (!down || now - e->boot_down_since_ms < RECALIBRATE_HOLD_MS) {
        return;
    }
    ESP_LOGI(TAG, "BOOT held: recalibrating");
    e->boot_down = false;
    tc_boot_calibrate(e->b, 0);
    e->face = tc_face_state_initial();
    show(e, TC_SCREEN_IDLE, 0.0f);
}

static void step(engine_t *e, tc_vec3_t accel, uint32_t now) {
    const tc_input_cfg_t *in = &e->b->cfg->input;
    const int before = e->face.stable;
    e->face = tc_face_step_hold(e->face, &e->b->calib, accel, now, in->face_window_deg, in->face_settle_ms,
                                e->b->cfg->home_face, TC_TILT_MAX_DEG);
    if (e->face.stable != before) {
        on_face_changed(e, e->face.stable, now);
    }
    check_arming(e, now);
    if (e->face.stable == e->b->cfg->home_face) {
        step_tilt(e, accel, now);
        check_recalibrate(e, now);
    }
    if (now - e->last_refresh_ms >= REFRESH_PERIOD_MS && lvgl_port_lock(0)) {
        tc_ui_refresh(tc_values_get, &e->values);
        lvgl_port_unlock();
        e->last_refresh_ms = now;
    }
}

static void engine_task(void *arg) {
    engine_t *e = arg;
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(LOOP_PERIOD_MS));
        tc_vec3_t accel;
        if (board_imu_read_accel(&accel) == ESP_OK) {
            step(e, accel, now_ms());
        }
    }
}

esp_err_t tc_engine_start(tc_boot_t *b) {
    const tc_input_cfg_t *in = &b->cfg->input;
    s_engine = (engine_t){
        .b = b,
        .tilt = {.sectors = TC_TILT_SECTORS, .threshold_deg = in->tilt_threshold_deg, .dwell_ms = in->tilt_dwell_ms,
                 .offset_deg = in->sector_offset_deg, .mirror = in->sector_mirror, .max_tilt_deg = TC_TILT_MAX_DEG},
        .face = tc_face_state_initial(),
        .tilt_state = tc_tilt_state_initial(),
        .values = {.cfg = b->cfg, .face = -1, .preset = -1},
        .armed_face = -1,
        .highlighted = -1,
    };
    show(&s_engine, TC_SCREEN_IDLE, 0.0f);
    const BaseType_t ok = xTaskCreate(engine_task, "engine", TASK_STACK, &s_engine, TASK_PRIORITY, NULL);
    return (ok == pdPASS) ? ESP_OK : ESP_ERR_NO_MEM;
}
