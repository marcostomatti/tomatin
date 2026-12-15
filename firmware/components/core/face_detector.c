#include "core/face_detector.h"

#include <stdbool.h>

int tc_face_nearest(const tc_face_calib_t *c, tc_vec3_t accel, float window_deg) {
    if (c == 0 || tc_vec3_norm(accel) < TC_FACE_FREE_FALL_G) {
        return TC_FACE_NONE;
    }
    int best = TC_FACE_NONE;
    float best_deg = window_deg;
    for (int i = 0; i < c->count && i < TC_MAX_FACES; i++) {
        const float deg = tc_vec3_angle_deg(accel, c->gravity[i]);
        if (deg <= best_deg) {
            best_deg = deg;
            best = i;
        }
    }
    return best;
}

tc_face_state_t tc_face_state_initial(void) {
    return (tc_face_state_t){TC_FACE_NONE, TC_FACE_NONE, 0};
}

tc_face_state_t tc_face_step(tc_face_state_t s, const tc_face_calib_t *c, tc_vec3_t accel,
                             uint32_t now_ms, float window_deg, uint32_t settle_ms) {
    const int nearest = tc_face_nearest(c, accel, window_deg);
    tc_face_state_t next = s;
    if (nearest != s.candidate) {
        next.candidate = nearest;
        next.candidate_since_ms = now_ms;
    }
    if (now_ms - next.candidate_since_ms >= settle_ms) {
        next.stable = next.candidate;
    }
    return next;
}

tc_face_state_t tc_face_step_hold(tc_face_state_t s, const tc_face_calib_t *c, tc_vec3_t accel, uint32_t now_ms,
                                  float window_deg, uint32_t settle_ms, int hold_face, float hold_exit_deg) {
    const bool holding = hold_face >= 0 && hold_face < c->count && s.stable == hold_face &&
                         tc_vec3_norm(accel) >= TC_FACE_FREE_FALL_G &&
                         tc_vec3_angle_deg(c->gravity[hold_face], accel) <= hold_exit_deg;
    if (holding) {
        return (tc_face_state_t){.stable = hold_face, .candidate = hold_face, .candidate_since_ms = now_ms};
    }
    return tc_face_step(s, c, accel, now_ms, window_deg, settle_ms);
}
