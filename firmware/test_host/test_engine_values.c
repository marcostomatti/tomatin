#include <string.h>
#include "unity.h"
#include "config/config_model.h"
#include "engine_values.h"

static tc_config_t cfg;

void setUp(void) {
    memset(&cfg, 0, sizeof cfg);
    cfg.face_count = 2;
    strcpy(cfg.faces[0].label, "o");
    strcpy(cfg.faces[1].label, "25");
    cfg.faces[1].action = (tc_action_t){TC_ACTION_TIMER, 1500};
}
void tearDown(void) {}

static bool get(const char *key, tc_values_t *v, char *buf) {
    return tc_values_get(key, buf, 16, v);
}

void test_face_and_preset_labels(void) {
    tc_values_t v = {.cfg = &cfg, .face = 0, .preset = 1};
    char buf[16];
    TEST_ASSERT_TRUE(get("face.label", &v, buf));
    TEST_ASSERT_EQUAL_STRING("o", buf);
    TEST_ASSERT_TRUE(get("preset.label", &v, buf));
    TEST_ASSERT_EQUAL_STRING("25", buf);
}

void test_preset_duration_is_mm_ss(void) {
    tc_values_t v = {.cfg = &cfg, .face = 1, .preset = 1};
    char buf[16];
    TEST_ASSERT_TRUE(get("preset.duration", &v, buf));
    TEST_ASSERT_EQUAL_STRING("25:00", buf);
    cfg.faces[1].action.duration_s = 65;
    TEST_ASSERT_TRUE(get("preset.duration", &v, buf));
    TEST_ASSERT_EQUAL_STRING("01:05", buf);
}

void test_no_face_or_preset_has_no_value(void) {
    tc_values_t v = {.cfg = &cfg, .face = -1, .preset = -1};
    char buf[16];
    TEST_ASSERT_FALSE(get("face.label", &v, buf));
    TEST_ASSERT_FALSE(get("preset.label", &v, buf));
    TEST_ASSERT_FALSE(get("preset.duration", &v, buf));
}

void test_face_without_timer_has_no_duration(void) {
    tc_values_t v = {.cfg = &cfg, .face = 0, .preset = 0};
    char buf[16];
    TEST_ASSERT_FALSE(get("preset.duration", &v, buf));
}

void test_later_keys_have_no_value_yet(void) {
    tc_values_t v = {.cfg = &cfg, .face = 0, .preset = 1};
    char buf[16];
    TEST_ASSERT_FALSE(get("time.hm", &v, buf));
    TEST_ASSERT_FALSE(get("alarm.since", &v, buf));
    TEST_ASSERT_FALSE(get("timer.remaining", &v, buf));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_face_and_preset_labels);
    RUN_TEST(test_preset_duration_is_mm_ss);
    RUN_TEST(test_no_face_or_preset_has_no_value);
    RUN_TEST(test_face_without_timer_has_no_duration);
    RUN_TEST(test_later_keys_have_no_value_yet);
    return UNITY_END();
}
