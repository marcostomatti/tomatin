#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "unity.h"
#include "config/config_model.h"

void setUp(void) {}
void tearDown(void) {}

#define FACES_OK "[{\"id\":\"home\",\"label\":\"o\"},{\"id\":\"f1\",\"label\":\"25\",\"action\":{\"type\":\"timer\",\"duration_s\":1500}}]"
#define DOC(faces, rest) "{\"schema_version\":1,\"faces\":" faces ",\"home_face\":\"home\"" rest "}"
#define SHA_OK "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"

static char *read_file(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    TEST_ASSERT_NOT_NULL_MESSAGE(f, path);
    fseek(f, 0, SEEK_END);
    const long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)size + 1);
    TEST_ASSERT_EQUAL_size_t((size_t)size, fread(buf, 1, (size_t)size, f));
    buf[size] = '\0';
    fclose(f);
    *len = (size_t)size;
    return buf;
}

static void expect_reject(const char *json, size_t len, const char *path) {
    tc_config_error_t err = {0};
    tc_config_t *cfg = tc_config_parse(json, len, &err);
    if (cfg != NULL) {
        tc_config_free(cfg);
    }
    TEST_ASSERT_NULL_MESSAGE(cfg, path);
    TEST_ASSERT_EQUAL_STRING(path, err.path);
    TEST_ASSERT_NOT_EQUAL(0, strlen(err.message));
}

static void expect_reject_str(const char *json, const char *path) {
    expect_reject(json, strlen(json), path);
}

void test_minimal_config_gets_defaults(void) {
    size_t len = 0;
    char *json = read_file("fixtures/minimal.json", &len);
    tc_config_error_t err = {0};
    tc_config_t *cfg = tc_config_parse(json, len, &err);
    free(json);
    TEST_ASSERT_NOT_NULL_MESSAGE(cfg, err.message);
    TEST_ASSERT_EQUAL_INT(TC_MODE_STANDALONE, cfg->mode);
    TEST_ASSERT_EQUAL_FLOAT(15.0f, cfg->input.tilt_threshold_deg);
    TEST_ASSERT_EQUAL_UINT32(500, cfg->input.tilt_dwell_ms);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, cfg->input.sector_offset_deg);
    TEST_ASSERT_FALSE(cfg->input.sector_mirror);
    TEST_ASSERT_EQUAL_UINT32(2000, cfg->input.arming_ms);
    TEST_ASSERT_EQUAL_UINT32(1000, cfg->input.long_press_ms);
    TEST_ASSERT_EQUAL_FLOAT(25.0f, cfg->input.face_window_deg);
    TEST_ASSERT_EQUAL_UINT32(300, cfg->input.face_settle_ms);
    TEST_ASSERT_EQUAL_UINT32(20, cfg->alarm.idle_timeout_s);
    TEST_ASSERT_EQUAL_STRING("simon", cfg->alarm.challenge);
    TEST_ASSERT_EQUAL_UINT8(3, cfg->alarm.rounds);
    TEST_ASSERT_EQUAL_UINT8(2, cfg->face_count);
    TEST_ASSERT_EQUAL_UINT8(0, cfg->home_face);
    TEST_ASSERT_EQUAL_INT(TC_ACTION_TIMER, cfg->faces[1].action.type);
    TEST_ASSERT_EQUAL_UINT32(1500, cfg->faces[1].action.duration_s);
    TEST_ASSERT_EQUAL_UINT8(0, cfg->screens[TC_SCREEN_IDLE].count);
    tc_config_free(cfg);
}

void test_full_config_parses(void) {
    size_t len = 0;
    char *json = read_file("fixtures/full.json", &len);
    tc_config_error_t err = {0};
    tc_config_t *cfg = tc_config_parse(json, len, &err);
    free(json);
    TEST_ASSERT_NOT_NULL_MESSAGE(cfg, err.message);
    TEST_ASSERT_EQUAL_UINT8(2, cfg->face_count);
    TEST_ASSERT_EQUAL_UINT8(2, cfg->screens[TC_SCREEN_RINGING].count);
    TEST_ASSERT_EQUAL_INT(TC_FONT_LARGE, cfg->screens[TC_SCREEN_RINGING].widgets[0].font);
    TEST_ASSERT_EQUAL_STRING("{alarm.since}", cfg->screens[TC_SCREEN_RINGING].widgets[0].text);
    const tc_widget_cfg_t *img = &cfg->screens[TC_SCREEN_IDLE].widgets[0];
    TEST_ASSERT_EQUAL_INT(TC_W_IMAGE, img->type);
    TEST_ASSERT_EQUAL_STRING("bg1", img->asset);
    TEST_ASSERT_EQUAL_UINT32(0xFFFFFF, cfg->screens[TC_SCREEN_IDLE].widgets[1].color);
    const tc_asset_ref_t *a = tc_config_find_asset(cfg, "bg1");
    TEST_ASSERT_NOT_NULL(a);
    TEST_ASSERT_EQUAL_UINT32(115212, a->size);
    TEST_ASSERT_NULL(tc_config_find_asset(cfg, "nope"));
    tc_config_free(cfg);
}

void test_color_is_parsed(void) {
    const char *json = DOC(FACES_OK, ",\"screens\":{\"idle\":[{\"widget\":\"label\",\"color\":\"#12ab9F\"}]}");
    tc_config_error_t err = {0};
    tc_config_t *cfg = tc_config_parse(json, strlen(json), &err);
    TEST_ASSERT_NOT_NULL_MESSAGE(cfg, err.message);
    TEST_ASSERT_EQUAL_HEX32(0x12AB9F, cfg->screens[TC_SCREEN_IDLE].widgets[0].color);
    tc_config_free(cfg);
}

void test_rejection_table(void) {
    expect_reject_str("{\"schema_version\":2,\"faces\":" FACES_OK ",\"home_face\":\"home\"}", "schema_version");
    expect_reject_str(DOC("[{\"id\":\"home\"},{\"id\":\"f1\"},{\"id\":\"f1\"}]", ""), "faces[2].id");
    expect_reject_str("{\"schema_version\":1,\"faces\":" FACES_OK ",\"home_face\":\"x\"}", "home_face");
    expect_reject_str(DOC("[{\"id\":\"home\"},{\"id\":\"f1\",\"action\":{\"type\":\"alarm\"}}]", ""),
                      "faces[1].action.type");
    expect_reject_str(DOC("[{\"id\":\"home\"},{\"id\":\"f1\",\"action\":{\"type\":\"timer\",\"duration_s\":0}}]", ""),
                      "faces[1].action.duration_s");
    expect_reject_str(DOC(FACES_OK, ",\"screens\":{\"menu\":[]}"), "screens.menu");
    expect_reject_str(DOC(FACES_OK, ",\"screens\":{\"idle\":[{\"widget\":\"button\"}]}"), "screens.idle[0].widget");
    expect_reject_str(DOC(FACES_OK, ",\"screens\":{\"idle\":[{\"widget\":\"label\",\"text\":\"{nope}\"}]}"),
                      "screens.idle[0].text");
    expect_reject_str(DOC(FACES_OK, ",\"screens\":{\"idle\":[{\"widget\":\"label\",\"text\":\"{alarm.since\"}]}"),
                      "screens.idle[0].text");
    expect_reject_str(DOC(FACES_OK, ",\"screens\":{\"idle\":[{\"widget\":\"image\",\"asset\":\"zz\"}]}"),
                      "screens.idle[0].asset");
    expect_reject_str(DOC(FACES_OK, ",\"assets\":[{\"id\":\"a\",\"sha256\":\"XYZ\",\"size\":10}]"),
                      "assets[0].sha256");
    expect_reject_str(DOC(FACES_OK, ",\"assets\":[{\"id\":\"a\",\"sha256\":\"" SHA_OK "\",\"size\":131073}]"),
                      "assets[0].size");
    expect_reject_str(DOC(FACES_OK, ",\"screens\":{\"idle\":[{\"widget\":\"label\",\"x\":241}]}"),
                      "screens.idle[0].x");
    expect_reject_str(DOC(FACES_OK, ",\"screens\":{\"idle\":[{\"widget\":\"label\",\"color\":\"red\"}]}"),
                      "screens.idle[0].color");
    expect_reject_str(DOC(FACES_OK, ",\"input\":{\"tilt_threshold_deg\":50}"), "input.tilt_threshold_deg");
    expect_reject_str(DOC(FACES_OK, ",\"alarm\":{\"challenge\":{\"type\":\"dance\"}}"), "alarm.challenge.type");
    expect_reject_str(DOC(FACES_OK, ",\"mode\":\"hybrid\""), "mode");
    expect_reject_str("{", "$");
    expect_reject_str("[]", "$");
}

void test_tilt_threshold_must_stay_below_home_exit(void) {
    expect_reject_str(DOC(FACES_OK, ",\"input\":{\"tilt_threshold_deg\":36}"), "input.tilt_threshold_deg");
    const char *ok = DOC(FACES_OK, ",\"input\":{\"tilt_threshold_deg\":35}");
    tc_config_error_t err = {0};
    tc_config_t *cfg = tc_config_parse(ok, strlen(ok), &err);
    TEST_ASSERT_NOT_NULL_MESSAGE(cfg, err.message);
    tc_config_free(cfg);
}

void test_too_many_widgets_rejected(void) {
    char json[4096];
    int n = snprintf(json, sizeof json, "{\"schema_version\":1,\"faces\":" FACES_OK
                     ",\"home_face\":\"home\",\"screens\":{\"idle\":[");
    for (int i = 0; i < TC_MAX_WIDGETS + 1; i++) {
        n += snprintf(json + n, sizeof json - (size_t)n, "%s{\"widget\":\"label\"}", i ? "," : "");
    }
    snprintf(json + n, sizeof json - (size_t)n, "]}}");
    expect_reject_str(json, "screens.idle");
}

void test_too_many_faces_rejected(void) {
    char json[4096];
    int n = snprintf(json, sizeof json, "{\"schema_version\":1,\"home_face\":\"f0\",\"faces\":[");
    for (int i = 0; i < TC_MAX_FACES + 1; i++) {
        n += snprintf(json + n, sizeof json - (size_t)n, "%s{\"id\":\"f%d\"}", i ? "," : "", i);
    }
    snprintf(json + n, sizeof json - (size_t)n, "]}");
    expect_reject_str(json, "faces");
}

void test_oversize_input_rejected(void) {
    const char *base = DOC(FACES_OK, "");
    const size_t len = TC_CONFIG_MAX_BYTES + 1;
    char *json = malloc(len + 1);
    memset(json, ' ', len);
    memcpy(json, base, strlen(base));
    json[len] = '\0';
    expect_reject(json, len, "$");
    free(json);
}

void test_max_widgets_accepted(void) {
    char json[4096];
    int n = snprintf(json, sizeof json, "{\"schema_version\":1,\"faces\":" FACES_OK
                     ",\"home_face\":\"home\",\"screens\":{\"idle\":[");
    for (int i = 0; i < TC_MAX_WIDGETS; i++) {
        n += snprintf(json + n, sizeof json - (size_t)n, "%s{\"widget\":\"label\"}", i ? "," : "");
    }
    snprintf(json + n, sizeof json - (size_t)n, "]}}");
    tc_config_error_t err = {0};
    tc_config_t *cfg = tc_config_parse(json, strlen(json), &err);
    TEST_ASSERT_NOT_NULL_MESSAGE(cfg, err.message);
    TEST_ASSERT_EQUAL_UINT8(TC_MAX_WIDGETS, cfg->screens[TC_SCREEN_IDLE].count);
    tc_config_free(cfg);
}

void test_default_config_parses(void) {
    size_t len = 0;
    char *json = read_file("../main/default_config.json", &len);
    tc_config_error_t err = {0};
    tc_config_t *cfg = tc_config_parse(json, len, &err);
    free(json);
    TEST_ASSERT_NOT_NULL_MESSAGE(cfg, err.message);
    TEST_ASSERT_EQUAL_UINT8(6, cfg->face_count);
    TEST_ASSERT_EQUAL_UINT32(2700, cfg->faces[5].action.duration_s);
    TEST_ASSERT_EQUAL_INT(TC_W_SECTOR_RING, cfg->screens[TC_SCREEN_IDLE].widgets[0].type);
    TEST_ASSERT_EQUAL_UINT8(2, cfg->screens[TC_SCREEN_PRESET].count);
    tc_config_free(cfg);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_minimal_config_gets_defaults);
    RUN_TEST(test_full_config_parses);
    RUN_TEST(test_color_is_parsed);
    RUN_TEST(test_rejection_table);
    RUN_TEST(test_tilt_threshold_must_stay_below_home_exit);
    RUN_TEST(test_too_many_widgets_rejected);
    RUN_TEST(test_too_many_faces_rejected);
    RUN_TEST(test_oversize_input_rejected);
    RUN_TEST(test_max_widgets_accepted);
    RUN_TEST(test_default_config_parses);
    return UNITY_END();
}
