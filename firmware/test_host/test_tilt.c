#include <math.h>
#include "unity.h"
#include "core/tilt.h"

static tc_tilt_params_t p;
static const tc_vec3_t HOME = {0.0f, 0.0f, 1.0f};

void setUp(void) {
    p = (tc_tilt_params_t){
        .sectors = TC_TILT_SECTORS, .threshold_deg = 15.0f, .dwell_ms = 500,
        .offset_deg = 0.0f, .mirror = false, .max_tilt_deg = 40.0f,
    };
}
void tearDown(void) {}

/* Gravity tilted by tilt_deg from HOME, toward screen angle toward_deg. */
static tc_vec3_t tilted(float tilt_deg, float toward_deg) {
    const float t = tilt_deg * (float)M_PI / 180.0f;
    const float a = toward_deg * (float)M_PI / 180.0f;
    return (tc_vec3_t){sinf(t) * cosf(a), sinf(t) * sinf(a), cosf(t)};
}

/* Runs samples every 10 ms in [from, to); returns the number of choices and the last one. */
static tc_tilt_state_t run(tc_tilt_state_t s, tc_vec3_t accel, uint32_t from, uint32_t to,
                           int *choices, int *last_chosen) {
    for (uint32_t now = from; now < to; now += 10) {
        tc_tilt_result_t r = tc_tilt_step(s, &p, HOME, accel, now);
        s = r.state;
        if (r.chosen >= 0) { (*choices)++; *last_chosen = r.chosen; }
    }
    return s;
}

void test_sector_boundaries(void) {
    TEST_ASSERT_EQUAL_INT(0, tc_tilt_sector_of(&p, 0.0f));
    TEST_ASSERT_EQUAL_INT(0, tc_tilt_sector_of(&p, 35.9f));
    TEST_ASSERT_EQUAL_INT(1, tc_tilt_sector_of(&p, 36.1f));
    TEST_ASSERT_EQUAL_INT(0, tc_tilt_sector_of(&p, 324.1f));
    TEST_ASSERT_EQUAL_INT(4, tc_tilt_sector_of(&p, 323.9f));
    TEST_ASSERT_EQUAL_INT(0, tc_tilt_sector_of(&p, 359.0f));
}

void test_screen_angle_follows_tilt_direction(void) {
    TEST_ASSERT_FLOAT_WITHIN(0.5f, 144.0f, tc_tilt_screen_angle_deg(HOME, tilted(20, 144), &p));
}

void test_mirror_flips_direction(void) {
    p.mirror = true;
    float a = tc_tilt_screen_angle_deg(HOME, tilted(20, 72), &p);
    TEST_ASSERT_EQUAL_INT(4, tc_tilt_sector_of(&p, a));
}

void test_offset_rotates_sectors(void) {
    p.offset_deg = 72.0f;
    float a = tc_tilt_screen_angle_deg(HOME, tilted(20, 0), &p);
    TEST_ASSERT_EQUAL_INT(1, tc_tilt_sector_of(&p, a));
}

void test_level_emits_nothing(void) {
    int n = 0, last = -1;
    run(tc_tilt_state_initial(), HOME, 0, 2000, &n, &last);
    TEST_ASSERT_EQUAL_INT(0, n);
}

void test_hold_past_dwell_chooses_once(void) {
    int n = 0, last = -1;
    tc_tilt_state_t s = run(tc_tilt_state_initial(), tilted(20, 144), 0, 500, &n, &last);
    TEST_ASSERT_EQUAL_INT(0, n);
    run(s, tilted(20, 144), 500, 2000, &n, &last);
    TEST_ASSERT_EQUAL_INT(1, n);
    TEST_ASSERT_EQUAL_INT(2, last);
}

void test_short_hold_chooses_nothing(void) {
    int n = 0, last = -1;
    tc_tilt_state_t s = run(tc_tilt_state_initial(), tilted(20, 144), 0, 300, &n, &last);
    run(s, HOME, 300, 2000, &n, &last);
    TEST_ASSERT_EQUAL_INT(0, n);
}

void test_relevel_allows_next_choice(void) {
    int n = 0, last = -1;
    tc_tilt_state_t s = run(tc_tilt_state_initial(), tilted(20, 144), 0, 600, &n, &last);
    s = run(s, tilted(8, 144), 600, 700, &n, &last);
    run(s, tilted(20, 144), 700, 1300, &n, &last);
    TEST_ASSERT_EQUAL_INT(2, n);
    TEST_ASSERT_EQUAL_INT(2, last);
}

void test_staying_above_relevel_band_blocks_next_choice(void) {
    int n = 0, last = -1;
    tc_tilt_state_t s = run(tc_tilt_state_initial(), tilted(20, 144), 0, 600, &n, &last);
    s = run(s, tilted(12, 144), 600, 700, &n, &last);   /* 12 deg: still above 15 - 5 */
    run(s, tilted(20, 144), 700, 1300, &n, &last);
    TEST_ASSERT_EQUAL_INT(1, n);
}

void test_moving_to_other_sector_restarts_dwell(void) {
    int n = 0, last = -1;
    tc_tilt_state_t s = run(tc_tilt_state_initial(), tilted(20, 72), 0, 300, &n, &last);
    s = run(s, tilted(20, 144), 300, 790, &n, &last);
    TEST_ASSERT_EQUAL_INT(0, n);
    run(s, tilted(20, 144), 790, 810, &n, &last);
    TEST_ASSERT_EQUAL_INT(1, n);
    TEST_ASSERT_EQUAL_INT(2, last);
}

void test_face_change_tilt_is_ignored(void) {
    int n = 0, last = -1;
    run(tc_tilt_state_initial(), tilted(60, 144), 0, 1000, &n, &last);
    TEST_ASSERT_EQUAL_INT(0, n);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_sector_boundaries);
    RUN_TEST(test_screen_angle_follows_tilt_direction);
    RUN_TEST(test_mirror_flips_direction);
    RUN_TEST(test_offset_rotates_sectors);
    RUN_TEST(test_level_emits_nothing);
    RUN_TEST(test_hold_past_dwell_chooses_once);
    RUN_TEST(test_short_hold_chooses_nothing);
    RUN_TEST(test_relevel_allows_next_choice);
    RUN_TEST(test_staying_above_relevel_band_blocks_next_choice);
    RUN_TEST(test_moving_to_other_sector_restarts_dwell);
    RUN_TEST(test_face_change_tilt_is_ignored);
    return UNITY_END();
}
