#include <stdlib.h>
#include <string.h>

#include "screen_internal.h"
/* lv_image_cache_drop is not public in LVGL 9.6; pinned by ~9.6.0. */
#include "src/lvgl_private.h"

#define SCREEN_SIZE 240
#define SCREEN_HALF 120
#define TENTHS_PER_DEG 10.0f
#define RENDER_LEN (TC_WIDGET_TEXT_LEN * 2)

tc_screen_t *tc_screen_build(const tc_screen_cfg_t *cfg, const tc_config_t *config, const tc_asset_store_t *assets,
                             float rotation_deg) {
    tc_screen_t *s = calloc(1, sizeof *s);
    if (s == NULL) {
        return NULL;
    }
    s->obj = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s->obj, lv_color_black(), 0);
    s->root = lv_obj_create(s->obj);
    lv_obj_remove_style_all(s->root);
    lv_obj_set_size(s->root, SCREEN_SIZE, SCREEN_SIZE);
    lv_obj_center(s->root);
    if (rotation_deg != 0.0f) {
        lv_obj_set_style_transform_pivot_x(s->root, SCREEN_HALF, 0);
        lv_obj_set_style_transform_pivot_y(s->root, SCREEN_HALF, 0);
        lv_obj_set_style_transform_rotation(s->root, (int32_t)(rotation_deg * TENTHS_PER_DEG), 0);
    }
    for (uint8_t i = 0; i < cfg->count; i++) {
        tc_widget_create(s, &cfg->widgets[i], config, assets);
    }
    return s;
}

lv_obj_t *tc_screen_obj(const tc_screen_t *s) {
    return (s != NULL) ? s->obj : NULL;
}

void tc_screen_refresh(tc_screen_t *s, tc_value_fn fn, void *ctx) {
    if (s == NULL) {
        return;
    }
    char text[RENDER_LEN];
    for (uint8_t i = 0; i < s->label_count; i++) {
        tc_template_render(&s->labels[i].tpl, fn, ctx, text, sizeof text);
        if (strcmp(lv_label_get_text(s->labels[i].label), text) != 0) {
            lv_label_set_text(s->labels[i].label, text);
        }
    }
}

void tc_screen_highlight(tc_screen_t *s, int sector) {
    if (s != NULL && s->ring != NULL) {
        ui_sector_ring_set(s->ring, sector);
    }
}

void tc_screen_destroy(tc_screen_t *s) {
    if (s == NULL) {
        return;
    }
    lv_obj_delete(s->obj);
    for (uint8_t i = 0; i < s->image_count; i++) {
        lv_image_cache_drop(s->image_srcs[i]);
    }
    free(s);
}
