#pragma once
/* Tilt-to-sector selection: tilting the device toward a sector of the screen
 * edge, and holding it there, chooses that sector once. */
#include <stdbool.h>
#include <stdint.h>
#include "core/vec3.h"

/* Number of screen-edge sectors: one per face around the screen face. */
#define TC_TILT_SECTORS 5
/* From LATCHED, the tilt must drop this far below the threshold to re-arm. */
#define TC_TILT_RELEVEL_BAND_DEG 5.0f
/* Beyond this the device is changing face, not tilting: the home face is held
 * up to here (tc_face_step_hold), and a tilt threshold must stay well below. */
#define TC_TILT_MAX_DEG 40.0f
#define TC_TILT_THRESHOLD_MAX_DEG 35.0f

typedef struct {
    int sectors;
    float threshold_deg;
    uint32_t dwell_ms;
    float offset_deg;
    bool mirror;
    float max_tilt_deg; /* beyond it the device is changing face, not tilting */
} tc_tilt_params_t;

typedef enum { TC_TILT_LEVEL, TC_TILT_HOLDING, TC_TILT_LATCHED } tc_tilt_phase_t;

typedef struct {
    tc_tilt_phase_t phase;
    int sector;
    uint32_t since_ms;
} tc_tilt_state_t;

typedef struct {
    tc_tilt_state_t state;
    int chosen; /* -1 when nothing was chosen this step */
} tc_tilt_result_t;

/* Direction of the tilt on the screen, 0..360 degrees, 0 = screen top. */
float tc_tilt_screen_angle_deg(tc_vec3_t home_gravity, tc_vec3_t accel, const tc_tilt_params_t *p);
/* Sector index for a screen angle; sector 0 is centred on 0 degrees. */
int tc_tilt_sector_of(const tc_tilt_params_t *p, float screen_angle_deg);

tc_tilt_state_t tc_tilt_state_initial(void);
tc_tilt_result_t tc_tilt_step(tc_tilt_state_t s, const tc_tilt_params_t *p, tc_vec3_t home_gravity,
                              tc_vec3_t accel, uint32_t now_ms);
