#include "selftest.h"

#include <stdio.h>

#include "esp_heap_caps.h"
#include "selftest_util.h"

#define SCREEN_SOAK_ROUNDS 500
#define CONFIG_SOAK_PAIRS 25 /* 50 applies, alternating A and B */
#define QUOTA_MAX_PUTS 40
#define RGB565_RED 0xF800u
#define RGB565_BLUE 0x001Fu

extern const char st_a_start[] asm("_binary_selftest_a_json_start");
extern const char st_a_end[] asm("_binary_selftest_a_json_end");
extern const char st_b_start[] asm("_binary_selftest_b_json_start");
extern const char st_b_end[] asm("_binary_selftest_b_json_end");
extern const char st_c_start[] asm("_binary_selftest_c_json_start");
extern const char st_c_end[] asm("_binary_selftest_c_json_end");

typedef struct {
    tc_boot_t *b;
    uint8_t *img;
    char sha_x[TC_SHA256_HEX_LEN + 1];
    char sha_y[TC_SHA256_HEX_LEN + 1];
} st_ctx_t;

/* The image cache must be empty once no screen shows an image: a cache that
 * keeps entries would sit in both baseline and final measurements unseen. */
static bool cache_empty(const char *test) {
    const size_t used = st_image_cache_used();
    if (used != 0) {
        printf("%s: image cache still holds %u bytes after clear\n", test, (unsigned)used);
    }
    return used == 0;
}

static void show_every_screen(tc_boot_t *b) {
    for (int id = 0; id < TC_SCREEN_COUNT; id++) {
        st_show(b, (tc_screen_id_t)id);
    }
}

/* 1. Every screen in turn, 500 rounds, with config A (240x240 image on idle). */
static bool test_screen_soak(st_ctx_t *c) {
    bool ok = st_put_image(c->b, c->img, RGB565_RED, c->sha_x) == TC_ASSET_OK &&
              st_apply(c->b, st_a_start, st_a_end, c->sha_x);
    show_every_screen(c->b); /* warm-up: fonts, image decoder, caches */
    st_clear();
    ok = ok && cache_empty("screen_soak warm-up");
    const st_mem_t base = st_measure();
    for (int round = 0; ok && round < SCREEN_SOAK_ROUNDS; round++) {
        show_every_screen(c->b);
    }
    st_clear();
    return st_report("screen_soak", base, st_measure(), false, ok && cache_empty("screen_soak"));
}

static bool apply_and_show(st_ctx_t *c, bool use_a) {
    const bool ok = use_a ? st_apply(c->b, st_a_start, st_a_end, c->sha_x)
                          : st_apply(c->b, st_b_start, st_b_end, c->sha_y);
    st_show(c->b, TC_SCREEN_IDLE);
    return ok;
}

/* 2. Apply A, B, A, B ... showing idle after each. */
static bool test_config_soak(st_ctx_t *c) {
    bool ok = st_put_image(c->b, c->img, RGB565_BLUE, c->sha_y) == TC_ASSET_OK;
    ok = ok && apply_and_show(c, true) && apply_and_show(c, false); /* warm-up */
    st_clear();
    const st_mem_t base = st_measure();
    for (int i = 0; ok && i < CONFIG_SOAK_PAIRS; i++) {
        ok = apply_and_show(c, true) && apply_and_show(c, false);
    }
    st_clear();
    return st_report("config_soak", base, st_measure(), true, ok && cache_empty("config_soak"));
}

static bool apply_c(st_ctx_t *c) {
    return st_apply(c->b, st_c_start, st_c_end, NULL);
}

/* 3. A (X), B (Y), C: X goes at once; Y goes once B is no longer last good. */
static bool test_asset_removal(st_ctx_t *c) {
    bool ok = apply_c(c) && apply_c(c); /* nothing referenced: store empty */
    const st_mem_t base = st_measure();
    ok = ok && st_put_image(c->b, c->img, RGB565_RED, c->sha_x) == TC_ASSET_OK &&
         st_apply(c->b, st_a_start, st_a_end, c->sha_x);
    ok = ok && st_put_image(c->b, c->img, RGB565_BLUE, c->sha_y) == TC_ASSET_OK &&
         st_apply(c->b, st_b_start, st_b_end, c->sha_y) && apply_c(c);
    const bool x_gone = !tc_asset_exists(&c->b->assets, c->sha_x, NULL);
    const bool y_kept = tc_asset_exists(&c->b->assets, c->sha_y, NULL); /* B is last good */
    ok = ok && apply_c(c);
    const bool y_gone = !tc_asset_exists(&c->b->assets, c->sha_y, NULL);
    if (!(x_gone && y_kept && y_gone)) {
        printf("asset_removal: x_gone=%d y_kept=%d y_gone=%d\n", x_gone, y_kept, y_gone);
    }
    return st_report("asset_removal", base, st_measure(), true, ok && x_gone && y_kept && y_gone);
}

/* 4. Put distinct images until the quota refuses one; nothing is written then. */
static bool test_quota(st_ctx_t *c) {
    const st_mem_t base = st_measure();
    int stored = 0;
    bool refused_cleanly = false;
    char sha[TC_SHA256_HEX_LEN + 1];
    for (int i = 0; i < QUOTA_MAX_PUTS; i++) {
        const uint32_t before = tc_asset_used_bytes(&c->b->assets);
        const tc_asset_err_t r = st_put_image(c->b, c->img, (uint16_t)(0x0101u * (i + 1)), sha);
        if (r == TC_ASSET_QUOTA) {
            refused_cleanly = tc_asset_used_bytes(&c->b->assets) == before;
            break;
        }
        if (r != TC_ASSET_OK) {
            break;
        }
        stored++;
    }
    const tc_config_t *keep[] = {c->b->cfg};
    const bool collected = tc_asset_gc(&c->b->assets, keep, 1) == stored;
    printf("quota: stored=%d refused_cleanly=%d collected=%d\n", stored, refused_cleanly, collected);
    return st_report("quota", base, st_measure(), true, stored > 0 && refused_cleanly && collected);
}

bool tc_selftest_run(tc_boot_t *b) {
    st_ctx_t c = {.b = b, .img = heap_caps_malloc(ST_IMAGE_BYTES, MALLOC_CAP_SPIRAM)};
    if (c.img == NULL) {
        printf("SELFTEST FAIL: setup no memory for the test image\n");
        printf("SELFTEST DONE pass=0 fail=4\n");
        return false;
    }
    const bool results[] = {test_screen_soak(&c), test_config_soak(&c), test_asset_removal(&c), test_quota(&c)};
    heap_caps_free(c.img);
    int pass = 0;
    for (size_t i = 0; i < sizeof results / sizeof results[0]; i++) {
        pass += results[i] ? 1 : 0;
    }
    const int fail = (int)(sizeof results / sizeof results[0]) - pass;
    printf("SELFTEST DONE pass=%d fail=%d\n", pass, fail);
    return fail == 0;
}
