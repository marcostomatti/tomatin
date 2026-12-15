#include <stdbool.h>
#include "unity.h"
#include "core/face_detector.h"
#include "core/tilt.h"

#define WINDOW_DEG 25.0f
#define SETTLE_MS 300u

static tc_face_calib_t calib;

static const tc_vec3_t FACE0 = {0.0f, 0.0f, 1.0f};
static const tc_vec3_t FACE1 = {0.894f, 0.0f, 0.447f};   /* 63.4 deg from FACE0 */
static const tc_vec3_t FACE2 = {0.0f, 0.0f, -1.0f};
static const tc_vec3_t BETWEEN_A = {0.5f, 0.0f, 0.866f};  /* 30 deg from 0, 33.4 deg from 1 */
static const tc_vec3_t BETWEEN_B = {0.545f, 0.0f, 0.839f}; /* 33 deg from 0, 30.4 deg from 1 */

void setUp(void) {
    calib = (tc_face_calib_t){0};
    calib.gravity[0] = FACE0;
    calib.gravity[1] = tc_vec3_normalize(FACE1);
    calib.gravity[2] = FACE2;
    calib.count = 3;
}
void tearDown(void) {}

static tc_face_state_t settle_on(tc_vec3_t accel, uint32_t *t) {
    tc_face_state_t s = tc_face_state_initial();
    for (; *t <= SETTLE_MS; *t += 20) {
        s = tc_face_step(s, &calib, accel, *t, WINDOW_DEG, SETTLE_MS);
    }
    return s;
}

void test_initial_state_is_none(void) {
    tc_face_state_t s = tc_face_state_initial();
    TEST_ASSERT_EQUAL_INT(TC_FACE_NONE, s.stable);
    TEST_ASSERT_EQUAL_INT(TC_FACE_NONE, s.candidate);
}

void test_nearest_picks_closest_within_window(void) {
    TEST_ASSERT_EQUAL_INT(0, tc_face_nearest(&calib, (tc_vec3_t){0.05f, 0.0f, 0.98f}, WINDOW_DEG));
    TEST_ASSERT_EQUAL_INT(2, tc_face_nearest(&calib, (tc_vec3_t){0.0f, 0.1f, -0.99f}, WINDOW_DEG));
}

void test_nearest_none_beyond_window(void) {
    TEST_ASSERT_EQUAL_INT(TC_FACE_NONE, tc_face_nearest(&calib, BETWEEN_A, WINDOW_DEG));
}

void test_free_fall_is_none(void) {
    TEST_ASSERT_EQUAL_INT(TC_FACE_NONE, tc_face_nearest(&calib, (tc_vec3_t){0.1f, 0.0f, 0.1f}, WINDOW_DEG));
}

void test_new_face_needs_settle_time(void) {
    uint32_t t = 0;
    tc_face_state_t s = settle_on(FACE0, &t);
    TEST_ASSERT_EQUAL_INT(0, s.stable);

    s = tc_face_step(s, &calib, FACE1, 1000, WINDOW_DEG, SETTLE_MS);
    s = tc_face_step(s, &calib, FACE1, 1200, WINDOW_DEG, SETTLE_MS);
    TEST_ASSERT_EQUAL_INT(0, s.stable);
    s = tc_face_step(s, &calib, FACE1, 1300, WINDOW_DEG, SETTLE_MS);
    TEST_ASSERT_EQUAL_INT(1, s.stable);
}

void test_brief_pass_does_not_change_stable(void) {
    uint32_t t = 0;
    tc_face_state_t s = settle_on(FACE0, &t);
    for (uint32_t now = 1000; now < 1100; now += 10) {
        s = tc_face_step(s, &calib, FACE1, now, WINDOW_DEG, SETTLE_MS);
        TEST_ASSERT_EQUAL_INT(0, s.stable);
    }
    for (uint32_t now = 1100; now < 2000; now += 10) {
        s = tc_face_step(s, &calib, FACE0, now, WINDOW_DEG, SETTLE_MS);
        TEST_ASSERT_EQUAL_INT(0, s.stable);
    }
}

void test_between_faces_settles_to_none_without_flicker(void) {
    uint32_t t = 0;
    tc_face_state_t s = settle_on(FACE0, &t);
    bool ever_one = false;
    for (uint32_t now = 1000; now <= 2000; now += 20) {
        tc_vec3_t sample = ((now / 20) % 2 == 0) ? BETWEEN_A : BETWEEN_B;
        s = tc_face_step(s, &calib, sample, now, WINDOW_DEG, SETTLE_MS);
        ever_one = ever_one || (s.stable == 1);
    }
    TEST_ASSERT_FALSE(ever_one);
    TEST_ASSERT_EQUAL_INT(TC_FACE_NONE, s.stable);
}

void test_held_face_survives_tilt_beyond_window(void) {
    tc_face_state_t s = {.stable = 0, .candidate = 0, .candidate_since_ms = 0};
    const tc_vec3_t tilt28 = {0.469f, 0.0f, 0.883f};
    const tc_vec3_t tilt20 = {0.342f, 0.0f, 0.940f};
    for (uint32_t t = 1000; t <= 2000; t += 20) {
        s = tc_face_step_hold(s, &calib, tilt28, t, WINDOW_DEG, SETTLE_MS, 0, TC_TILT_MAX_DEG);
    }
    TEST_ASSERT_EQUAL_INT(0, s.stable);
    s = tc_face_step_hold(s, &calib, tilt20, 2020, WINDOW_DEG, SETTLE_MS, 0, TC_TILT_MAX_DEG);
    TEST_ASSERT_EQUAL_INT(0, s.stable);
}

void test_held_face_released_past_exit_angle(void) {
    tc_face_state_t s = {.stable = 0, .candidate = 0, .candidate_since_ms = 0};
    const tc_vec3_t tilt45 = {0.707f, 0.0f, 0.707f};
    for (uint32_t t = 1000; t <= 2000; t += 20) {
        s = tc_face_step_hold(s, &calib, tilt45, t, WINDOW_DEG, SETTLE_MS, 0, TC_TILT_MAX_DEG);
    }
    TEST_ASSERT_NOT_EQUAL(0, s.stable);
}

void test_hold_does_not_widen_entry(void) {
    tc_face_state_t s = tc_face_state_initial();
    const tc_vec3_t tilt28 = {0.469f, 0.0f, 0.883f};
    for (uint32_t t = 1000; t <= 2000; t += 20) {
        s = tc_face_step_hold(s, &calib, tilt28, t, WINDOW_DEG, SETTLE_MS, 0, TC_TILT_MAX_DEG);
    }
    TEST_ASSERT_EQUAL_INT(TC_FACE_NONE, s.stable);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_initial_state_is_none);
    RUN_TEST(test_nearest_picks_closest_within_window);
    RUN_TEST(test_nearest_none_beyond_window);
    RUN_TEST(test_free_fall_is_none);
    RUN_TEST(test_new_face_needs_settle_time);
    RUN_TEST(test_brief_pass_does_not_change_stable);
    RUN_TEST(test_between_faces_settles_to_none_without_flicker);
    RUN_TEST(test_held_face_survives_tilt_beyond_window);
    RUN_TEST(test_held_face_released_past_exit_angle);
    RUN_TEST(test_hold_does_not_widen_entry);
    return UNITY_END();
}
