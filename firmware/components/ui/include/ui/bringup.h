#pragma once
/* Bring-up screen: raw accelerometer, screen angle, tilt sector and face. */
#include "core/vec3.h"

void ui_bringup_show(void);
/* sector and face are -1 when none. Call with the LVGL lock held. */
void ui_bringup_update(tc_vec3_t accel, float screen_angle_deg, int sector, int face);
