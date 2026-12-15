#pragma once
/* A ring of TC_TILT_SECTORS arcs around the round screen. Sector k is
 * centred k * (360 / sectors) degrees clockwise from 12 o'clock. */
#include <stdint.h>
#include "lvgl.h"

lv_obj_t *ui_sector_ring_create(lv_obj_t *parent, int32_t diameter, uint32_t highlight_rgb);
/* Fills sector k in the highlight colour; -1 clears every sector. */
void ui_sector_ring_set(lv_obj_t *ring, int sector);
