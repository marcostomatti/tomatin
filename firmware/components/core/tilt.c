#include "core/tilt.h"

#include <math.h>

#include "core/face_detector.h"

#define RAD_TO_DEG (180.0f / 3.14159265358979f)
#define BASIS_MIN_LEN 0.1f

static float wrap_deg(float deg) {
    float w = fmodf(deg, 360.0f);
    return (w < 0.0f) ? w + 360.0f : w;
}

/* An in-plane axis perpendicular to h: the x axis projected, or y when h is near x. */
static tc_vec3_t plane_axis(tc_vec3_t h) {
    const tc_vec3_t axes[2] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}};
    for (int i = 0; i < 2; i++) {
        const tc_vec3_t u = tc_vec3_sub(axes[i], tc_vec3_scale(h, tc_vec3_dot(axes[i], h)));
        if (tc_vec3_norm(u) >= BASIS_MIN_LEN) {
            return tc_vec3_normalize(u);
        }
    }
    return axes[0];
}

float tc_tilt_screen_angle_deg(tc_vec3_t home_gravity, tc_vec3_t accel, const tc_tilt_params_t *p) {
    const tc_vec3_t h = tc_vec3_normalize(home_gravity);
    const tc_vec3_t u = plane_axis(h);
    const tc_vec3_t v = tc_vec3_cross(h, u);
    const tc_vec3_t flat = tc_vec3_sub(accel, tc_vec3_scale(h, tc_vec3_dot(accel, h)));
    float deg = atan2f(tc_vec3_dot(flat, v), tc_vec3_dot(flat, u)) * RAD_TO_DEG;
    if (p->mirror) {
        deg = -deg;
    }
    return wrap_deg(deg + p->offset_deg);
}

int tc_tilt_sector_of(const tc_tilt_params_t *p, float screen_angle_deg) {
    const int n = (p->sectors > 0) ? p->sectors : TC_TILT_SECTORS;
    const float width = 360.0f / (float)n;
    const int idx = (int)floorf(wrap_deg(screen_angle_deg + width / 2.0f) / width);
    return idx % n;
}

tc_tilt_state_t tc_tilt_state_initial(void) {
    return (tc_tilt_state_t){TC_TILT_LEVEL, -1, 0};
}

static tc_tilt_result_t result(tc_tilt_phase_t phase, int sector, uint32_t since, int chosen) {
    return (tc_tilt_result_t){{phase, sector, since}, chosen};
}

tc_tilt_result_t tc_tilt_step(tc_tilt_state_t s, const tc_tilt_params_t *p, tc_vec3_t home_gravity,
                              tc_vec3_t accel, uint32_t now_ms) {
    const float tilt = tc_vec3_angle_deg(accel, home_gravity);
    if (tc_vec3_norm(accel) < TC_FACE_FREE_FALL_G || tilt > p->max_tilt_deg) {
        return result(TC_TILT_LEVEL, -1, now_ms, -1);
    }
    const int sector = tc_tilt_sector_of(p, tc_tilt_screen_angle_deg(home_gravity, accel, p));

    switch (s.phase) {
    case TC_TILT_LEVEL:
        if (tilt >= p->threshold_deg) {
            return result(TC_TILT_HOLDING, sector, now_ms, -1);
        }
        return result(TC_TILT_LEVEL, -1, s.since_ms, -1);
    case TC_TILT_HOLDING:
        if (tilt < p->threshold_deg) {
            return result(TC_TILT_LEVEL, -1, now_ms, -1);
        }
        if (sector != s.sector) {
            return result(TC_TILT_HOLDING, sector, now_ms, -1);
        }
        if (now_ms - s.since_ms >= p->dwell_ms) {
            return result(TC_TILT_LATCHED, sector, now_ms, sector);
        }
        return result(TC_TILT_HOLDING, sector, s.since_ms, -1);
    case TC_TILT_LATCHED:
    default:
        if (tilt < p->threshold_deg - TC_TILT_RELEVEL_BAND_DEG) {
            return result(TC_TILT_LEVEL, -1, now_ms, -1);
        }
        return result(TC_TILT_LATCHED, s.sector, s.since_ms, -1);
    }
}
