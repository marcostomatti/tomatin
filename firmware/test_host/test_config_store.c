#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "unity.h"
#include "config/config_store.h"

static char root[64];
static tc_asset_store_t assets;

#define SHA_X "abababababababababababababababababababababababababababababababab"
#define CFG(label, extra) \
    "{\"schema_version\":1,\"faces\":[{\"id\":\"home\",\"label\":\"" label "\"}],\"home_face\":\"home\"" extra "}"
#define WITH_X ",\"assets\":[{\"id\":\"x\",\"sha256\":\"" SHA_X "\",\"size\":4}]"

static bool fake_hash(const uint8_t *data, size_t len, char out[TC_SHA256_HEX_LEN + 1]) {
    const uint8_t b = (len > 0) ? data[0] : 0;
    for (int i = 0; i < TC_SHA256_HEX_LEN; i += 2) {
        snprintf(out + i, 3, "%02x", b);
    }
    return true;
}

static void rm_dir(const char *sub) {
    char cmd[160];
    snprintf(cmd, sizeof cmd, "rm -rf '%s/%s'", root, sub);
    TEST_ASSERT_EQUAL_INT(0, system(cmd));
}

void setUp(void) {
    snprintf(root, sizeof root, "/tmp/tc_store_XXXXXX");
    TEST_ASSERT_NOT_NULL(mkdtemp(root));
    assets = (tc_asset_store_t){.max_asset_bytes = TC_ASSET_MAX_BYTES, .quota_bytes = TC_ASSET_DEFAULT_QUOTA_BYTES,
                                .hash = fake_hash};
    snprintf(assets.root, sizeof assets.root, "%s", root);
    tc_config_store_set_fail_after(-1);
}

void tearDown(void) {
    tc_config_store_set_fail_after(-1);
    rm_dir("config");
    rm_dir("assets");
    rmdir(root);
}

static tc_store_err_t apply(const char *json) {
    tc_config_error_t err = {0};
    return tc_config_store_apply(root, &assets, json, strlen(json), &err);
}

static void expect_active_label(const char *label) {
    tc_config_error_t err = {0};
    tc_config_t *cfg = tc_config_store_load_active(root, &err);
    TEST_ASSERT_NOT_NULL_MESSAGE(cfg, err.message);
    TEST_ASSERT_EQUAL_STRING(label, cfg->faces[0].label);
    tc_config_free(cfg);
}

static bool file_exists(const char *rel) {
    char p[160];
    struct stat st;
    snprintf(p, sizeof p, "%s/%s", root, rel);
    return stat(p, &st) == 0;
}

static void put_x(void) {
    const uint8_t data[4] = {0xab, 1, 2, 3};
    TEST_ASSERT_EQUAL_INT(TC_ASSET_OK, tc_asset_put(&assets, SHA_X, data, sizeof data));
}

void test_apply_then_load_round_trip(void) {
    TEST_ASSERT_EQUAL_INT(TC_STORE_OK, apply(CFG("A", "")));
    expect_active_label("A");
}

void test_load_with_nothing_stored_is_null(void) {
    tc_config_error_t err = {0};
    TEST_ASSERT_NULL(tc_config_store_load_active(root, &err));
}

void test_invalid_config_keeps_previous(void) {
    TEST_ASSERT_EQUAL_INT(TC_STORE_OK, apply(CFG("A", "")));
    tc_config_error_t err = {0};
    const char *broken = "{\"schema_version\":1}";
    TEST_ASSERT_EQUAL_INT(TC_STORE_INVALID, tc_config_store_apply(root, &assets, broken, strlen(broken), &err));
    TEST_ASSERT_EQUAL_STRING("faces", err.path);
    expect_active_label("A");
}

void test_missing_asset_rejected(void) {
    tc_config_error_t err = {0};
    const char *json = CFG("A", WITH_X);
    TEST_ASSERT_EQUAL_INT(TC_STORE_MISSING_ASSET, tc_config_store_apply(root, &assets, json, strlen(json), &err));
    TEST_ASSERT_EQUAL_STRING("assets[0]", err.path);
    TEST_ASSERT_FALSE(file_exists("config/active.json"));
}

void test_asset_with_wrong_size_rejected(void) {
    put_x();
    const char *json = CFG("A", ",\"assets\":[{\"id\":\"x\",\"sha256\":\"" SHA_X "\",\"size\":5}]");
    TEST_ASSERT_EQUAL_INT(TC_STORE_MISSING_ASSET, apply(json));
}

void test_failed_write_keeps_previous(void) {
    TEST_ASSERT_EQUAL_INT(TC_STORE_OK, apply(CFG("A", "")));
    tc_config_store_set_fail_after(0);
    TEST_ASSERT_EQUAL_INT(TC_STORE_IO, apply(CFG("B", "")));
    tc_config_store_set_fail_after(-1);
    expect_active_label("A");
    TEST_ASSERT_FALSE(file_exists("config/active.tmp"));
}

void test_corrupt_active_falls_back_to_last_good(void) {
    TEST_ASSERT_EQUAL_INT(TC_STORE_OK, apply(CFG("A", "")));
    TEST_ASSERT_EQUAL_INT(TC_STORE_OK, apply(CFG("B", "")));
    char p[160];
    snprintf(p, sizeof p, "%s/config/active.json", root);
    FILE *f = fopen(p, "wb");
    fputs("{", f);
    fclose(f);
    expect_active_label("A");
}

void test_apply_collects_unused_assets(void) {
    put_x();
    TEST_ASSERT_EQUAL_INT(TC_STORE_OK, apply(CFG("A", WITH_X)));
    TEST_ASSERT_EQUAL_INT(TC_STORE_OK, apply(CFG("B", "")));
    TEST_ASSERT_TRUE_MESSAGE(tc_asset_exists(&assets, SHA_X, NULL), "last good still uses X");
    TEST_ASSERT_EQUAL_INT(TC_STORE_OK, apply(CFG("C", "")));
    TEST_ASSERT_FALSE(tc_asset_exists(&assets, SHA_X, NULL));
    TEST_ASSERT_EQUAL_UINT32(0, tc_asset_used_bytes(&assets));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_apply_then_load_round_trip);
    RUN_TEST(test_load_with_nothing_stored_is_null);
    RUN_TEST(test_invalid_config_keeps_previous);
    RUN_TEST(test_missing_asset_rejected);
    RUN_TEST(test_asset_with_wrong_size_rejected);
    RUN_TEST(test_failed_write_keeps_previous);
    RUN_TEST(test_corrupt_active_falls_back_to_last_good);
    RUN_TEST(test_apply_collects_unused_assets);
    return UNITY_END();
}
