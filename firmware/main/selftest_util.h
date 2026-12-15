#pragma once
/* Helpers for selftest.c: measurement, images, config apply and display. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "boot.h"
#include "config/config_model.h"

#define ST_IMAGE_W 240
#define ST_IMAGE_H 240
#define ST_IMAGE_BYTES (12 + ST_IMAGE_W * ST_IMAGE_H * 2) /* header + RGB565 */

typedef struct {
    size_t internal_free;
    size_t spiram_free;
    size_t storage_used;
} st_mem_t;

st_mem_t st_measure(void);
/* Prints SELFTEST PASS/FAIL for one test; RAM may not drop, storage may not
 * grow, by more than their tolerances. */
bool st_report(const char *test, st_mem_t baseline, st_mem_t measured, bool check_storage, bool extra_ok);

/* Generates a one-colour image, stores it, and writes its hash to sha_out. */
tc_asset_err_t st_put_image(tc_boot_t *b, uint8_t *buf, uint16_t rgb565, char sha_out[TC_SHA256_HEX_LEN + 1]);
/* Applies an embedded config template ("__SHA__" replaced by sha, if given),
 * then loads the active config into b->cfg. */
bool st_apply(tc_boot_t *b, const char *tpl_start, const char *tpl_end, const char *sha);
/* Shows screen id of b->cfg and renders it at once. */
void st_show(tc_boot_t *b, tc_screen_id_t id);
/* Bytes held by LVGL's image cache; 0 once no screen shows an image. */
size_t st_image_cache_used(void);
/* Destroys the shown screen. */
void st_clear(void);
