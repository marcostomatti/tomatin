#include "unity.h"
#include "core/vec3.h"

void setUp(void) {}
void tearDown(void) {}

void test_angle_between_axes_is_90(void) {
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 90.0f,
        tc_vec3_angle_deg((tc_vec3_t){1, 0, 0}, (tc_vec3_t){0, 1, 0}));
}

void test_angle_with_zero_vector_is_180(void) {
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 180.0f,
        tc_vec3_angle_deg((tc_vec3_t){0, 0, 0}, (tc_vec3_t){0, 0, 1}));
}

void test_angle_opposite_is_180(void) {
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 180.0f,
        tc_vec3_angle_deg((tc_vec3_t){0, 0, 2}, (tc_vec3_t){0, 0, -1}));
}

void test_normalize_zero_stays_zero(void) {
    tc_vec3_t v = tc_vec3_normalize((tc_vec3_t){0, 0, 0});
    TEST_ASSERT_EQUAL_FLOAT(0.0f, tc_vec3_norm(v));
}

void test_normalize_gives_unit_length(void) {
    tc_vec3_t v = tc_vec3_normalize((tc_vec3_t){3, 0, 4});
    TEST_ASSERT_FLOAT_WITHIN(1e-5f, 1.0f, tc_vec3_norm(v));
    TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.6f, v.x);
}

void test_cross_of_x_and_y_is_z(void) {
    tc_vec3_t z = tc_vec3_cross((tc_vec3_t){1, 0, 0}, (tc_vec3_t){0, 1, 0});
    TEST_ASSERT_FLOAT_WITHIN(1e-6f, 1.0f, z.z);
    TEST_ASSERT_FLOAT_WITHIN(1e-6f, 0.0f, z.x);
}

void test_sub_scale_dot(void) {
    tc_vec3_t d = tc_vec3_sub((tc_vec3_t){3, 2, 1}, (tc_vec3_t){1, 1, 1});
    tc_vec3_t s = tc_vec3_scale(d, 2.0f);
    TEST_ASSERT_FLOAT_WITHIN(1e-6f, 4.0f, s.x);
    TEST_ASSERT_FLOAT_WITHIN(1e-6f, 2.0f, s.y);
    TEST_ASSERT_FLOAT_WITHIN(1e-6f, 10.0f, tc_vec3_dot(s, (tc_vec3_t){2, 1, 0}));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_angle_between_axes_is_90);
    RUN_TEST(test_angle_with_zero_vector_is_180);
    RUN_TEST(test_angle_opposite_is_180);
    RUN_TEST(test_normalize_zero_stays_zero);
    RUN_TEST(test_normalize_gives_unit_length);
    RUN_TEST(test_cross_of_x_and_y_is_z);
    RUN_TEST(test_sub_scale_dot);
    return UNITY_END();
}
