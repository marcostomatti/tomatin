#include "selftest_util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config/config_store.h"
#include "esp_heap_caps.h"
#include "esp_littlefs.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "selftest.h"
/* The image cache size is not public in LVGL 9.6; pinned by ~9.6.0. */
#include "src/lvgl_private.h"
#include "ui/screen_manager.h"

static const char *TAG = "selftest";

#define RAM_TOLERANCE_BYTES 1024
#define STORAGE_TOLERANCE_BYTES 8192
#define SHA_PLACEHOLDER "__SHA__"

size_t tc_selftest_make_image(uint8_t *buf, size_t cap, uint16_t w, uint16_t h, uint16_t rgb565) {
    const size_t pixels = (size_t)w * h;
    const size_t total = sizeof(lv_image_header_t) + pixels * 2;
    if (buf == NULL || cap < total) {
        return 0;
    }
    const lv_image_header_t hdr = {
        .magic = LV_IMAGE_HEADER_MAGIC,
        .cf = LV_COLOR_FORMAT_RGB565,
        .w = w,
        .h = h,
        .stride = (uint32_t)w * 2,
    };
    memcpy(buf, &hdr, sizeof hdr);
    uint8_t *px = buf + sizeof hdr;
    for (size_t i = 0; i < pixels; i++) {
        px[2 * i] = (uint8_t)(rgb565 & 0xFF);
        px[2 * i + 1] = (uint8_t)(rgb565 >> 8);
    }
    return total;
}

st_mem_t st_measure(void) {
    size_t total = 0;
    size_t used = 0;
    if (esp_littlefs_info("storage", &total, &used) != ESP_OK) {
        used = 0;
    }
    return (st_mem_t){
        .internal_free = heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
        .spiram_free = heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
        .storage_used = used,
    };
}

static bool ram_ok(size_t baseline_free, size_t measured_free) {
    return measured_free + RAM_TOLERANCE_BYTES >= baseline_free;
}

bool st_report(const char *test, st_mem_t base, st_mem_t now, bool check_storage, bool extra_ok) {
    bool ok = extra_ok;
    if (!ram_ok(base.internal_free, now.internal_free)) {
        printf("SELFTEST FAIL: %s internal_free %u %u\n", test, (unsigned)now.internal_free,
               (unsigned)base.internal_free);
        ok = false;
    }
    if (!ram_ok(base.spiram_free, now.spiram_free)) {
        printf("SELFTEST FAIL: %s spiram_free %u %u\n", test, (unsigned)now.spiram_free, (unsigned)base.spiram_free);
        ok = false;
    }
    if (check_storage && now.storage_used > base.storage_used + STORAGE_TOLERANCE_BYTES) {
        printf("SELFTEST FAIL: %s storage_used %u %u\n", test, (unsigned)now.storage_used,
               (unsigned)base.storage_used);
        ok = false;
    }
    if (!extra_ok) {
        printf("SELFTEST FAIL: %s check failed (see log above)\n", test);
    }
    if (ok) {
        printf("SELFTEST PASS: %s\n", test);
    }
    return ok;
}

tc_asset_err_t st_put_image(tc_boot_t *b, uint8_t *buf, uint16_t rgb565, char sha_out[TC_SHA256_HEX_LEN + 1]) {
    const size_t len = tc_selftest_make_image(buf, ST_IMAGE_BYTES, ST_IMAGE_W, ST_IMAGE_H, rgb565);
    if (len == 0 || !b->assets.hash(buf, len, sha_out)) {
        return TC_ASSET_IO;
    }
    return tc_asset_put(&b->assets, sha_out, buf, len);
}

/* Copies the template with the placeholder replaced; caller frees. */
static char *fill_template(const char *start, const char *end, const char *sha, size_t *len_out) {
    const size_t tpl_len = (size_t)(end - start) - 1; /* EMBED_TXTFILES adds a NUL */
    char *out = malloc(tpl_len + TC_SHA256_HEX_LEN + 1);
    if (out == NULL) {
        return NULL;
    }
    memcpy(out, start, tpl_len);
    out[tpl_len] = '\0';
    char *at = (sha != NULL) ? strstr(out, SHA_PLACEHOLDER) : NULL;
    if (at != NULL) {
        const size_t tail = strlen(at + strlen(SHA_PLACEHOLDER));
        memmove(at + TC_SHA256_HEX_LEN, at + strlen(SHA_PLACEHOLDER), tail + 1);
        memcpy(at, sha, TC_SHA256_HEX_LEN);
    }
    *len_out = strlen(out);
    return out;
}

bool st_apply(tc_boot_t *b, const char *tpl_start, const char *tpl_end, const char *sha) {
    size_t len = 0;
    char *json = fill_template(tpl_start, tpl_end, sha, &len);
    if (json == NULL) {
        return false;
    }
    tc_config_error_t err = {0};
    const tc_store_err_t r = tc_config_store_apply(TC_STORAGE_ROOT, &b->assets, json, len, &err);
    free(json);
    if (r != TC_STORE_OK) {
        ESP_LOGE(TAG, "apply failed (%d) at %s: %s", (int)r, err.path, err.message);
        return false;
    }
    tc_config_t *cfg = tc_config_store_load_active(TC_STORAGE_ROOT, &err);
    if (cfg == NULL) {
        return false;
    }
    st_clear(); /* the shown screen was built from the old config */
    tc_config_free(b->cfg);
    b->cfg = cfg;
    return true;
}

void st_show(tc_boot_t *b, tc_screen_id_t id) {
    if (lvgl_port_lock(0)) {
        tc_ui_show(id, b->cfg, &b->assets, 0.0f);
        lv_refr_now(NULL);
        lvgl_port_unlock();
    }
}

void st_clear(void) {
    if (lvgl_port_lock(0)) {
        tc_ui_clear();
        lv_refr_now(NULL);
        lvgl_port_unlock();
    }
}

size_t st_image_cache_used(void) {
    lv_cache_t *cache = LV_GLOBAL_DEFAULT()->img_cache;
    return (cache != NULL) ? lv_cache_get_size(cache, NULL) : 0;
}
