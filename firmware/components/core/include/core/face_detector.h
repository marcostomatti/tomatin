#pragma once
/* Which calibrated face of the case is down, with a settle time so a face
 * passed through while the device moves never becomes the stable face. */
#include <stdint.h>
#include "core/vec3.h"

#define TC_FACE_NONE (-1)
#define TC_MAX_FACES 20
/* Below this magnitude (in g) the device is falling or being shaken. */
#define TC_FACE_FREE_FALL_G 0.3f

typedef struct {
    tc_vec3_t gravity[TC_MAX_FACES]; /* normalised; index = config face index */
    int count;
} tc_face_calib_t;

typedef struct {
    int stable;
    int candidate;
    uint32_t candidate_since_ms;
} tc_face_state_t;

/* Closest calibrated face within window_deg of accel, or TC_FACE_NONE. */
int tc_face_nearest(const tc_face_calib_t *c, tc_vec3_t accel, float window_deg);

tc_face_state_t tc_face_state_initial(void);

/* Returns the next state. The stable face changes only after the nearest face
 * (or TC_FACE_NONE) has been the same for settle_ms. */
/* Like tc_face_step, but while hold_face is the stable face it stays stable
 * until gravity is more than hold_exit_deg from it (a tilt, not a face change).
 * Entering hold_face still needs window_deg. */
tc_face_state_t tc_face_step_hold(tc_face_state_t s, const tc_face_calib_t *c, tc_vec3_t accel, uint32_t now_ms,
                                  float window_deg, uint32_t settle_ms, int hold_face, float hold_exit_deg);
tc_face_state_t tc_face_step(tc_face_state_t s, const tc_face_calib_t *c, tc_vec3_t accel,
                             uint32_t now_ms, float window_deg, uint32_t settle_ms);
