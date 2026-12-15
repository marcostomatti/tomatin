#pragma once
/* Builds one LVGL screen from a config screen description, and tears it down
 * completely: every object, and every image it loaded from the image cache.
 * All functions need the LVGL lock held. */
#include "assets/asset_store.h"
#include "config/config_model.h"
#include "core/binding.h"
#include "lvgl.h"

typedef struct tc_screen tc_screen_t;

/* NULL when out of memory. rotation_deg turns the whole layout (screen
 * visible from a side face). */
tc_screen_t *tc_screen_build(const tc_screen_cfg_t *cfg, const tc_config_t *config, const tc_asset_store_t *assets,
                             float rotation_deg);
lv_obj_t *tc_screen_obj(const tc_screen_t *s);
/* Re-renders bound labels only; unchanged text is not redrawn. */
void tc_screen_refresh(tc_screen_t *s, tc_value_fn fn, void *ctx);
/* -1 clears; no-op without a sector_ring. */
void tc_screen_highlight(tc_screen_t *s, int sector);
/* Deletes the object tree, drops each loaded image from the cache, frees s.
 * The screen must not be the active one. */
void tc_screen_destroy(tc_screen_t *s);
