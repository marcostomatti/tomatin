#include "unity.h"
#include "core/still.h"

#define N 50
#define MAX_DEV_G 0.03f

void setUp(void) {}
void tearDown(void) {}

static void fill_still(tc_vec3_t *s) {
    for (int i = 0; i < N; i++) {
        const float jitter = (i % 2 == 0) ? 0.01f : -0.01f;
        s[i] = (tc_vec3_t){jitter, -jitter, 1.0f + jitter};
    }
}

void test_still_samples_give_mean(void) {
    tc_vec3_t s[N];
    tc_vec3_t mean = {0};
    fill_still(s);
    TEST_ASSERT_TRUE(tc_still_mean(s, N, MAX_DEV_G, &mean));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, mean.x);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 1.0f, mean.z);
}

void test_moving_samples_not_still(void) {
    tc_vec3_t s[N];
    tc_vec3_t mean = {0};
    fill_still(s);
    s[17] = (tc_vec3_t){0.2f, 0.0f, 1.0f};
    TEST_ASSERT_FALSE(tc_still_mean(s, N, MAX_DEV_G, &mean));
}

void test_no_samples_not_still(void) {
    tc_vec3_t mean = {0};
    TEST_ASSERT_FALSE(tc_still_mean(NULL, 0, MAX_DEV_G, &mean));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_still_samples_give_mean);
    RUN_TEST(test_moving_samples_not_still);
    RUN_TEST(test_no_samples_not_still);
    return UNITY_END();
}
