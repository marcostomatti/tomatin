#include "unity.h"
#include "core/face_view.h"

#define VISIBLE_MAX_DEG 75.0f

static tc_tilt_params_t p;
static const tc_vec3_t HOME = {0.0f, 0.0f, 1.0f};

void setUp(void) {
    p = (tc_tilt_params_t){
        .sectors = TC_TILT_SECTORS, .threshold_deg = 15.0f, .dwell_ms = 500,
        .offset_deg = 0.0f, .mirror = false, .max_tilt_deg = 40.0f,
    };
}
void tearDown(void) {}

void test_home_face_visible_no_rotation(void) {
    tc_face_view_t v = tc_face_view(HOME, HOME, &p, VISIBLE_MAX_DEG);
    TEST_ASSERT_TRUE(v.screen_visible);
    TEST_ASSERT_FLOAT_WITHIN(0.5f, 0.0f, v.rotation_deg);
}

void test_neighbour_face_visible(void) {
    tc_face_view_t v = tc_face_view(HOME, (tc_vec3_t){0.894f, 0.0f, 0.447f}, &p, VISIBLE_MAX_DEG);
    TEST_ASSERT_TRUE(v.screen_visible);
}

void test_far_face_not_visible(void) {
    tc_face_view_t v = tc_face_view(HOME, (tc_vec3_t){0.894f, 0.0f, -0.447f}, &p, VISIBLE_MAX_DEG);
    TEST_ASSERT_FALSE(v.screen_visible);
}

void test_opposite_face_not_visible(void) {
    tc_face_view_t v = tc_face_view(HOME, (tc_vec3_t){0.0f, 0.0f, -1.0f}, &p, VISIBLE_MAX_DEG);
    TEST_ASSERT_FALSE(v.screen_visible);
}

void test_rotation_points_content_uphill(void) {
    const tc_vec3_t face = {0.0f, 0.894f, 0.447f};
    tc_face_view_t v = tc_face_view(HOME, face, &p, VISIBLE_MAX_DEG);
    TEST_ASSERT_FLOAT_WITHIN(0.5f, tc_tilt_screen_angle_deg(HOME, face, &p), v.rotation_deg);
    TEST_ASSERT_FLOAT_WITHIN(0.5f, 90.0f, v.rotation_deg);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_home_face_visible_no_rotation);
    RUN_TEST(test_neighbour_face_visible);
    RUN_TEST(test_far_face_not_visible);
    RUN_TEST(test_opposite_face_not_visible);
    RUN_TEST(test_rotation_points_content_uphill);
    return UNITY_END();
}
