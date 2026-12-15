#include "ui/bringup.h"

#include "esp_log.h"
#include "lvgl.h"
#include "ui/sector_ring.h"

static const char *TAG = "bringup";

#define RING_DIAMETER 236
#define RING_RGB 0x2FA4FFu
#define ACCEL_Y_OFS (-30)
#define ANGLE_Y_OFS 10
#define FACE_Y_OFS 40

static lv_obj_t *s_accel;
static lv_obj_t *s_angle;
static lv_obj_t *s_face;
static lv_obj_t *s_ring;

static lv_obj_t *add_label(lv_obj_t *parent, int32_t y_ofs) {
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_style_text_color(label, lv_color_white(), 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_14, 0);
    lv_obj_align(label, LV_ALIGN_CENTER, 0, y_ofs);
    lv_label_set_text(label, "");
    return label;
}

static void on_press(lv_event_t *e) {
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    ESP_LOGI(TAG, "touch press at (%d, %d)", (int)p.x, (int)p.y);
    (void)e;
}

void ui_bringup_show(void) {
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    s_ring = ui_sector_ring_create(screen, RING_DIAMETER, RING_RGB);
    s_accel = add_label(screen, ACCEL_Y_OFS);
    s_angle = add_label(screen, ANGLE_Y_OFS);
    s_face = add_label(screen, FACE_Y_OFS);
    lv_obj_add_event_cb(screen, on_press, LV_EVENT_PRESSED, NULL);
    lv_screen_load_anim(screen, LV_SCREEN_LOAD_ANIM_NONE, 0, 0, true); /* deletes the previous screen */
}

void ui_bringup_update(tc_vec3_t accel, float screen_angle_deg, int sector, int face) {
    if (s_accel == NULL) {
        return;
    }
    lv_label_set_text_fmt(s_accel, "%.2f  %.2f  %.2f", (double)accel.x, (double)accel.y, (double)accel.z);
    lv_label_set_text_fmt(s_angle, "angle %.0f  sector %d", (double)screen_angle_deg, sector);
    lv_label_set_text_fmt(s_face, "face %d", face);
    ui_sector_ring_set(s_ring, sector);
}
