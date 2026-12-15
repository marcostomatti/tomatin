#include <string.h>
#include "unity.h"
#include "core/binding.h"

void setUp(void) {}
void tearDown(void) {}

static bool value_0500(const char *key, char *buf, size_t len, void *ctx) {
    (void)key; (void)ctx;
    strncpy(buf, "05:00", len - 1);
    buf[len - 1] = '\0';
    return true;
}

static bool value_missing(const char *key, char *buf, size_t len, void *ctx) {
    (void)key; (void)buf; (void)len; (void)ctx;
    return false;
}

void test_plain_text_is_one_segment(void) {
    tc_template_t t;
    TEST_ASSERT_EQUAL_INT(TC_TPL_OK, tc_template_parse("Ready", &t));
    TEST_ASSERT_EQUAL_INT(1, t.count);
    TEST_ASSERT_EQUAL_INT(TC_SEG_TEXT, t.seg[0].kind);
    TEST_ASSERT_EQUAL_STRING("Ready", t.seg[0].text);
}

void test_empty_text_has_no_segments(void) {
    tc_template_t t;
    TEST_ASSERT_EQUAL_INT(TC_TPL_OK, tc_template_parse("", &t));
    TEST_ASSERT_EQUAL_INT(0, t.count);
}

void test_key_then_text(void) {
    tc_template_t t;
    TEST_ASSERT_EQUAL_INT(TC_TPL_OK, tc_template_parse("{alarm.since} ago", &t));
    TEST_ASSERT_EQUAL_INT(2, t.count);
    TEST_ASSERT_EQUAL_INT(TC_SEG_KEY, t.seg[0].kind);
    TEST_ASSERT_EQUAL_STRING("alarm.since", t.seg[0].text);
    TEST_ASSERT_EQUAL_STRING(" ago", t.seg[1].text);
}

void test_unclosed_brace_rejected(void) {
    tc_template_t t;
    TEST_ASSERT_EQUAL_INT(TC_TPL_UNCLOSED, tc_template_parse("{alarm.since", &t));
}

void test_unknown_key_rejected(void) {
    tc_template_t t;
    TEST_ASSERT_EQUAL_INT(TC_TPL_UNKNOWN_KEY, tc_template_parse("{nope}", &t));
}

void test_too_many_segments_rejected(void) {
    tc_template_t t;
    TEST_ASSERT_EQUAL_INT(TC_TPL_TOO_LONG,
        tc_template_parse("{time.hm}a{time.hm}b{time.hm}c{time.hm}d{time.hm}", &t));
}

void test_overlong_literal_rejected(void) {
    char src[TC_TPL_SEG_LEN + 8];
    memset(src, 'x', sizeof src - 1);
    src[sizeof src - 1] = '\0';
    tc_template_t t;
    TEST_ASSERT_EQUAL_INT(TC_TPL_TOO_LONG, tc_template_parse(src, &t));
}

void test_known_keys(void) {
    TEST_ASSERT_TRUE(tc_binding_key_known("alarm.count"));
    TEST_ASSERT_TRUE(tc_binding_key_known("time.hm"));
    TEST_ASSERT_FALSE(tc_binding_key_known("alarm"));
}

void test_render_substitutes_values(void) {
    tc_template_t t;
    char out[32];
    tc_template_parse("{alarm.since} ago", &t);
    tc_template_render(&t, value_0500, NULL, out, sizeof out);
    TEST_ASSERT_EQUAL_STRING("05:00 ago", out);
}

void test_render_missing_value_shows_dashes(void) {
    tc_template_t t;
    char out[32];
    tc_template_parse("{alarm.since} ago", &t);
    tc_template_render(&t, value_missing, NULL, out, sizeof out);
    TEST_ASSERT_EQUAL_STRING("-- ago", out);
}

void test_render_truncates_safely(void) {
    tc_template_t t;
    char out[4];
    tc_template_parse("{alarm.since} ago", &t);
    size_t n = tc_template_render(&t, value_0500, NULL, out, sizeof out);
    TEST_ASSERT_EQUAL_size_t(3, n);
    TEST_ASSERT_EQUAL_STRING("05:", out);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_plain_text_is_one_segment);
    RUN_TEST(test_empty_text_has_no_segments);
    RUN_TEST(test_key_then_text);
    RUN_TEST(test_unclosed_brace_rejected);
    RUN_TEST(test_unknown_key_rejected);
    RUN_TEST(test_too_many_segments_rejected);
    RUN_TEST(test_overlong_literal_rejected);
    RUN_TEST(test_known_keys);
    RUN_TEST(test_render_substitutes_values);
    RUN_TEST(test_render_missing_value_shows_dashes);
    RUN_TEST(test_render_truncates_safely);
    return UNITY_END();
}
