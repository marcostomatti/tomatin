#include "ui/sector_ring.h"

#include "core/tilt.h"

#define RING_WIDTH 12
#define SECTOR_GAP_DEG 4
#define DIM_RGB 0x303030u
#define LV_ARC_ZERO_TO_TOP_DEG 90 /* LVGL's 0 degrees is 3 o'clock */

static int32_t wrap360(int32_t deg) {
    return ((deg % 360) + 360) % 360;
}

lv_obj_t *ui_sector_ring_create(lv_obj_t *parent, int32_t diameter, uint32_t highlight_rgb) {
    lv_obj_t *ring = lv_obj_create(parent);
    lv_obj_remove_style_all(ring);
    lv_obj_set_size(ring, diameter, diameter);
    lv_obj_center(ring);
    lv_obj_set_clickable(ring, false);
    lv_obj_set_user_data(ring, (void *)(uintptr_t)highlight_rgb);
    const int32_t width = 360 / TC_TILT_SECTORS;
    for (int k = 0; k < TC_TILT_SECTORS; k++) {
        const int32_t centre = k * width - LV_ARC_ZERO_TO_TOP_DEG;
        lv_obj_t *arc = lv_arc_create(ring);
        lv_obj_set_size(arc, diameter, diameter);
        lv_obj_center(arc);
        lv_obj_remove_style(arc, NULL, LV_PART_KNOB);
        lv_obj_set_clickable(arc, false);
        lv_obj_set_style_arc_opa(arc, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_set_style_arc_width(arc, RING_WIDTH, LV_PART_INDICATOR);
        lv_obj_set_style_arc_rounded(arc, false, LV_PART_INDICATOR);
        lv_arc_set_bg_angles(arc, 0, 360);
        lv_arc_set_angles(arc, wrap360(centre - width / 2 + SECTOR_GAP_DEG / 2),
                          wrap360(centre + width / 2 - SECTOR_GAP_DEG / 2));
    }
    ui_sector_ring_set(ring, -1);
    return ring;
}

void ui_sector_ring_set(lv_obj_t *ring, int sector) {
    const uint32_t highlight = (uint32_t)(uintptr_t)lv_obj_get_user_data(ring);
    const uint32_t n = lv_obj_get_child_count(ring);
    for (uint32_t k = 0; k < n; k++) {
        const uint32_t rgb = ((int)k == sector) ? highlight : DIM_RGB;
        lv_obj_set_style_arc_color(lv_obj_get_child(ring, (int32_t)k), lv_color_hex(rgb), LV_PART_INDICATOR);
    }
}
