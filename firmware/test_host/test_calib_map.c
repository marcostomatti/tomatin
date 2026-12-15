#include <stdio.h>
#include <string.h>
#include "unity.h"
#include "core/calib_map.h"

void setUp(void) {}
void tearDown(void) {}

static const tc_calib_record_t REC_A = {"a", {0.0f, 0.0f, 1.0f}};
static const tc_calib_record_t REC_B = {"b", {0.0f, 2.0f, 0.0f}};

void test_map_orders_by_config_faces(void) {
    const char ids[2][16] = {"b", "a"};
    const tc_calib_record_t recs[2] = {REC_A, REC_B};
    tc_face_calib_t out;
    size_t missing = 99;
    TEST_ASSERT_TRUE(tc_calib_map(ids, 2, recs, 2, &out, &missing));
    TEST_ASSERT_EQUAL_INT(2, out.count);
    TEST_ASSERT_FLOAT_WITHIN(1e-5f, 1.0f, out.gravity[0].y);  /* b, normalised */
    TEST_ASSERT_FLOAT_WITHIN(1e-5f, 1.0f, out.gravity[1].z);  /* a */
}

void test_map_reports_first_missing(void) {
    const char ids[2][16] = {"a", "c"};
    const tc_calib_record_t recs[1] = {REC_A};
    tc_face_calib_t out;
    size_t missing = 99;
    TEST_ASSERT_FALSE(tc_calib_map(ids, 2, recs, 1, &out, &missing));
    TEST_ASSERT_EQUAL_size_t(1, missing);
}

void test_map_ignores_extra_records(void) {
    const char ids[1][16] = {"a"};
    const tc_calib_record_t recs[2] = {REC_B, REC_A};
    tc_face_calib_t out;
    size_t missing = 99;
    TEST_ASSERT_TRUE(tc_calib_map(ids, 1, recs, 2, &out, &missing));
    TEST_ASSERT_EQUAL_INT(1, out.count);
}

void test_map_rejects_too_many_faces(void) {
    char ids[TC_MAX_FACES + 1][16];
    memset(ids, 0, sizeof ids);
    tc_face_calib_t out;
    size_t missing = 99;
    TEST_ASSERT_FALSE(tc_calib_map((const char (*)[16])ids, TC_MAX_FACES + 1, NULL, 0, &out, &missing));
}

static const char CFG_IDS[2][16] = {"home", "t5"};

void test_merge_drops_stale_records_when_full(void) {
    tc_calib_record_t records[TC_MAX_FACES];
    for (int i = 0; i < TC_MAX_FACES; i++) {
        snprintf(records[i].id, sizeof records[i].id, "old%d", i);
        records[i].gravity = (tc_vec3_t){0, 0, 1};
    }
    const size_t n = tc_calib_merge(records, TC_MAX_FACES, CFG_IDS, 2, "home", (tc_vec3_t){0, 1, 0});
    TEST_ASSERT_EQUAL_size_t(1, n);
    TEST_ASSERT_EQUAL_STRING("home", records[0].id);
    TEST_ASSERT_EQUAL_FLOAT(1.0f, records[0].gravity.y);
}

void test_merge_keeps_config_faces_and_adds_new(void) {
    tc_calib_record_t records[TC_MAX_FACES] = {{"x", {1, 0, 0}}, {"home", {0, 0, 1}}};
    const size_t n = tc_calib_merge(records, 2, CFG_IDS, 2, "t5", (tc_vec3_t){0, 1, 0});
    TEST_ASSERT_EQUAL_size_t(2, n);
    TEST_ASSERT_EQUAL_STRING("home", records[0].id);
    TEST_ASSERT_EQUAL_STRING("t5", records[1].id);
}

void test_merge_replaces_existing_vector(void) {
    tc_calib_record_t records[TC_MAX_FACES] = {{"home", {0, 0, 1}}, {"t5", {1, 0, 0}}};
    const size_t n = tc_calib_merge(records, 2, CFG_IDS, 2, "t5", (tc_vec3_t){0, 1, 0});
    TEST_ASSERT_EQUAL_size_t(2, n);
    TEST_ASSERT_EQUAL_FLOAT(1.0f, records[1].gravity.y);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_map_orders_by_config_faces);
    RUN_TEST(test_map_reports_first_missing);
    RUN_TEST(test_map_ignores_extra_records);
    RUN_TEST(test_map_rejects_too_many_faces);
    RUN_TEST(test_merge_drops_stale_records_when_full);
    RUN_TEST(test_merge_keeps_config_faces_and_adds_new);
    RUN_TEST(test_merge_replaces_existing_vector);
    return UNITY_END();
}
