#pragma once
/* How the screen looks from each face: whether it can be seen, and the
 * rotation that keeps its content upright. Derived from calibration, so the
 * firmware does not assume a case shape. */
#include <stdbool.h>
#include "core/tilt.h"
#include "core/vec3.h"

/* Spec: the screen is visible when its normal is within about 75 deg of up. */
#define TC_FACE_VISIBLE_MAX_DEG 75.0f

typedef struct {
    bool screen_visible;
    float rotation_deg;
} tc_face_view_t;

tc_face_view_t tc_face_view(tc_vec3_t home_gravity, tc_vec3_t face_gravity, const tc_tilt_params_t *p,
                            float visible_max_deg);
