#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "unity.h"
#include "assets/asset_store.h"

static char root[64];
static tc_asset_store_t store;

/* Test hash: the hex of the first byte, repeated to 64 characters. */
static bool fake_hash(const uint8_t *data, size_t len, char out[TC_SHA256_HEX_LEN + 1]) {
    const uint8_t b = (len > 0) ? data[0] : 0;
    for (int i = 0; i < TC_SHA256_HEX_LEN; i += 2) {
        snprintf(out + i, 3, "%02x", b);
    }
    return true;
}

static void sha_of(uint8_t first, char out[TC_SHA256_HEX_LEN + 1]) {
    fake_hash(&first, 1, out);
}

static void remove_tree(const char *dir) {
    char sub[128];
    snprintf(sub, sizeof sub, "%s/assets", dir);
    DIR *d = opendir(sub);
    if (d != NULL) {
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            if (e->d_name[0] == '.') continue;
            char p[256];
            snprintf(p, sizeof p, "%s/%s", sub, e->d_name);
            unlink(p);
        }
        closedir(d);
        rmdir(sub);
    }
    rmdir(dir);
}

void setUp(void) {
    snprintf(root, sizeof root, "/tmp/tc_assets_XXXXXX");
    TEST_ASSERT_NOT_NULL(mkdtemp(root));
    store = (tc_asset_store_t){.max_asset_bytes = TC_ASSET_MAX_BYTES, .quota_bytes = TC_ASSET_DEFAULT_QUOTA_BYTES,
                               .hash = fake_hash};
    snprintf(store.root, sizeof store.root, "%s", root);
}

void tearDown(void) {
    remove_tree(root);
}

static tc_asset_err_t put_bytes(uint8_t first, size_t len) {
    uint8_t *data = calloc(1, len);
    data[0] = first;
    char sha[TC_SHA256_HEX_LEN + 1];
    sha_of(first, sha);
    const tc_asset_err_t r = tc_asset_put(&store, sha, data, len);
    free(data);
    return r;
}

static tc_config_t *config_with(uint8_t first) {
    tc_config_t *cfg = calloc(1, sizeof *cfg);
    snprintf(cfg->assets[0].id, TC_ID_LEN, "a");
    sha_of(first, cfg->assets[0].sha256);
    cfg->asset_count = 1;
    return cfg;
}

static bool exists(uint8_t first) {
    char sha[TC_SHA256_HEX_LEN + 1];
    sha_of(first, sha);
    return tc_asset_exists(&store, sha, NULL);
}

void test_put_then_exists_with_size(void) {
    TEST_ASSERT_EQUAL_INT(TC_ASSET_OK, put_bytes(0xab, 10));
    char sha[TC_SHA256_HEX_LEN + 1];
    sha_of(0xab, sha);
    uint32_t size = 0;
    TEST_ASSERT_TRUE(tc_asset_exists(&store, sha, &size));
    TEST_ASSERT_EQUAL_UINT32(10, size);
    char path[256], expected[256];
    TEST_ASSERT_TRUE(tc_asset_path(&store, sha, path, sizeof path));
    snprintf(expected, sizeof expected, "%s/assets/%s.bin", root, sha);
    TEST_ASSERT_EQUAL_STRING(expected, path);
}

void test_put_hash_mismatch_writes_nothing(void) {
    uint8_t data[10] = {0x01};
    char wrong[TC_SHA256_HEX_LEN + 1];
    sha_of(0x02, wrong);
    TEST_ASSERT_EQUAL_INT(TC_ASSET_HASH_MISMATCH, tc_asset_put(&store, wrong, data, sizeof data));
    TEST_ASSERT_EQUAL_UINT32(0, tc_asset_used_bytes(&store));
}

void test_put_too_big_rejected(void) {
    TEST_ASSERT_EQUAL_INT(TC_ASSET_TOO_BIG, put_bytes(0x01, TC_ASSET_MAX_BYTES + 1));
    TEST_ASSERT_EQUAL_UINT32(0, tc_asset_used_bytes(&store));
}

void test_put_over_quota_writes_nothing(void) {
    store.quota_bytes = 1000;
    TEST_ASSERT_EQUAL_INT(TC_ASSET_OK, put_bytes(0x01, 800));
    TEST_ASSERT_EQUAL_INT(TC_ASSET_QUOTA, put_bytes(0x02, 300));
    TEST_ASSERT_EQUAL_UINT32(800, tc_asset_used_bytes(&store));
    TEST_ASSERT_FALSE(exists(0x02));
}

void test_put_existing_hash_writes_nothing(void) {
    TEST_ASSERT_EQUAL_INT(TC_ASSET_OK, put_bytes(0x01, 100));
    store.quota_bytes = 100; /* a second write of the same bytes would exceed it */
    TEST_ASSERT_EQUAL_INT(TC_ASSET_OK, put_bytes(0x01, 100));
    TEST_ASSERT_EQUAL_UINT32(100, tc_asset_used_bytes(&store));
}

void test_gc_deletes_unreferenced(void) {
    put_bytes(0x01, 10);
    put_bytes(0x02, 10);
    tc_config_t *keep = config_with(0x02);
    const tc_config_t *const list[] = {keep};
    TEST_ASSERT_EQUAL_INT(1, tc_asset_gc(&store, list, 1));
    TEST_ASSERT_FALSE(exists(0x01));
    TEST_ASSERT_TRUE(exists(0x02));
    free(keep);
}

void test_gc_keeps_last_good_assets(void) {
    put_bytes(0x01, 10);
    put_bytes(0x02, 10);
    tc_config_t *active = config_with(0x02);
    tc_config_t *last_good = config_with(0x01);
    const tc_config_t *const list[] = {active, last_good};
    TEST_ASSERT_EQUAL_INT(0, tc_asset_gc(&store, list, 2));
    TEST_ASSERT_TRUE(exists(0x01));
    TEST_ASSERT_TRUE(exists(0x02));
    free(active);
    free(last_good);
}

void test_gc_removes_tmp_leftovers(void) {
    put_bytes(0x01, 10); /* creates the assets directory */
    char sha[TC_SHA256_HEX_LEN + 1], p[256];
    sha_of(0x07, sha);
    snprintf(p, sizeof p, "%s/assets/%s.tmp", root, sha);
    FILE *f = fopen(p, "wb");
    fputs("partial", f);
    fclose(f);
    tc_config_t *keep = config_with(0x01);
    const tc_config_t *const list[] = {keep};
    TEST_ASSERT_EQUAL_INT(1, tc_asset_gc(&store, list, 1));
    struct stat st;
    TEST_ASSERT_NOT_EQUAL(0, stat(p, &st));
    free(keep);
}

void test_used_bytes_return_to_baseline_after_gc(void) {
    const uint32_t baseline = tc_asset_used_bytes(&store);
    put_bytes(0x01, 500);
    put_bytes(0x02, 700);
    TEST_ASSERT_EQUAL_UINT32(baseline + 1200, tc_asset_used_bytes(&store));
    TEST_ASSERT_EQUAL_INT(2, tc_asset_gc(&store, NULL, 0));
    TEST_ASSERT_EQUAL_UINT32(baseline, tc_asset_used_bytes(&store));
}

void test_gc_on_missing_directory_deletes_nothing(void) {
    TEST_ASSERT_EQUAL_INT(0, tc_asset_gc(&store, NULL, 0));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_put_then_exists_with_size);
    RUN_TEST(test_put_hash_mismatch_writes_nothing);
    RUN_TEST(test_put_too_big_rejected);
    RUN_TEST(test_put_over_quota_writes_nothing);
    RUN_TEST(test_put_existing_hash_writes_nothing);
    RUN_TEST(test_gc_deletes_unreferenced);
    RUN_TEST(test_gc_keeps_last_good_assets);
    RUN_TEST(test_gc_removes_tmp_leftovers);
    RUN_TEST(test_used_bytes_return_to_baseline_after_gc);
    RUN_TEST(test_gc_on_missing_directory_deletes_nothing);
    return UNITY_END();
}
