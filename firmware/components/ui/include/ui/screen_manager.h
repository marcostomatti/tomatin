#pragma once
/* Shows one config screen at a time. Switching first loads a permanent blank
 * screen and destroys the old one, so at most one tc_screen_t (and its
 * images) exists. All functions need the LVGL lock held. */
#include "assets/asset_store.h"
#include "config/config_model.h"
#include "core/binding.h"

void tc_ui_show(tc_screen_id_t id, const tc_config_t *config, const tc_asset_store_t *assets, float rotation_deg);
void tc_ui_refresh(tc_value_fn fn, void *ctx);
void tc_ui_highlight(int sector);
/* Destroys the shown screen, leaving the blank one (used by the self-test). */
void tc_ui_clear(void);
