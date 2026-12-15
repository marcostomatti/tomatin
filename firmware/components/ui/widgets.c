#include <stdio.h>

#include "esp_log.h"
#include "screen_internal.h"
#include "ui/sector_ring.h"

static const char *TAG = "widgets";

#define SCREEN_HALF 120
#define RING_DEFAULT_DIAMETER 236
#define ARC_DEFAULT_SIZE 200
#define ARC_WIDTH 8
#define CLOCK_TEMPLATE "{time.hm}"

static const lv_font_t *font_of(tc_font_t f) {
    switch (f) {
    case TC_FONT_SMALL: return &lv_font_montserrat_14;
    case TC_FONT_LARGE: return &lv_font_montserrat_40;
    default: return &lv_font_montserrat_20;
    }
}

/* Positions obj with its centre at the widget's (x, y) in 240x240 coordinates. */
static void place(lv_obj_t *obj, const tc_widget_cfg_t *w) {
    if (w->w > 0 && w->h > 0) {
        lv_obj_set_size(obj, w->w, w->h);
    }
    lv_obj_align(obj, LV_ALIGN_CENTER, w->x - SCREEN_HALF, w->y - SCREEN_HALF);
}

static bool make_label(tc_screen_t *s, const tc_widget_cfg_t *w, const char *text) {
    tc_bound_label_t *b = &s->labels[s->label_count];
    if (tc_template_parse(text, &b->tpl) != TC_TPL_OK) {
        ESP_LOGW(TAG, "template rejected: %s", text);
        return false;
    }
    b->label = lv_label_create(s->root);
    lv_obj_set_style_text_font(b->label, font_of(w->font), 0);
    lv_obj_set_style_text_color(b->label, lv_color_hex(w->color), 0);
    lv_obj_set_style_text_align(b->label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(b->label, "");
    place(b->label, w);
    s->label_count++;
    return true;
}

static bool make_image(tc_screen_t *s, const tc_widget_cfg_t *w, const tc_config_t *config,
                       const tc_asset_store_t *assets) {
    const tc_asset_ref_t *ref = tc_config_find_asset(config, w->asset);
    if (ref == NULL || !tc_asset_exists(assets, ref->sha256, NULL)) {
        ESP_LOGW(TAG, "image asset %s not stored; skipped", w->asset);
        return false;
    }
    char *src = s->image_srcs[s->image_count];
    snprintf(src, TC_IMAGE_SRC_LEN, "S:/assets/%s.bin", ref->sha256);
    lv_obj_t *img = lv_image_create(s->root);
    lv_image_set_src(img, src);
    place(img, w);
    s->image_count++;
    return true;
}

static bool make_arc(tc_screen_t *s, const tc_widget_cfg_t *w) {
    lv_obj_t *arc = lv_arc_create(s->root);
    lv_obj_set_size(arc, ARC_DEFAULT_SIZE, ARC_DEFAULT_SIZE);
    place(arc, w);
    lv_obj_remove_style(arc, NULL, LV_PART_KNOB);
    lv_obj_set_clickable(arc, false);
    lv_obj_set_style_arc_width(arc, ARC_WIDTH, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, ARC_WIDTH, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, lv_color_hex(w->color), LV_PART_INDICATOR);
    return true;
}

static bool make_ring(tc_screen_t *s, const tc_widget_cfg_t *w) {
    const int32_t d = (w->w > 0) ? w->w : RING_DEFAULT_DIAMETER;
    s->ring = ui_sector_ring_create(s->root, d, w->color);
    lv_obj_align(s->ring, LV_ALIGN_CENTER, w->x - SCREEN_HALF, w->y - SCREEN_HALF);
    return true;
}

static bool make_challenge_area(tc_screen_t *s, const tc_widget_cfg_t *w) {
    lv_obj_t *area = lv_obj_create(s->root);
    lv_obj_remove_style_all(area);
    lv_obj_set_clickable(area, false);
    place(area, w);
    return true;
}

bool tc_widget_create(tc_screen_t *s, const tc_widget_cfg_t *w, const tc_config_t *config,
                      const tc_asset_store_t *assets) {
    switch (w->type) {
    case TC_W_LABEL: return make_label(s, w, w->text);
    case TC_W_CLOCK: return make_label(s, w, CLOCK_TEMPLATE);
    case TC_W_IMAGE: return make_image(s, w, config, assets);
    case TC_W_ARC: return make_arc(s, w);
    case TC_W_SECTOR_RING: return make_ring(s, w);
    case TC_W_CHALLENGE: return make_challenge_area(s, w);
    }
    return false;
}
