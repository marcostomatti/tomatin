#include "ui/screen_manager.h"

#include "esp_log.h"
#include "ui/screen.h"

static const char *TAG = "ui";

static tc_screen_t *s_current;
static lv_obj_t *s_blank;

static void load_blank(void) {
    if (s_blank == NULL) {
        s_blank = lv_obj_create(NULL);
        lv_obj_set_style_bg_color(s_blank, lv_color_black(), 0);
    }
    lv_screen_load(s_blank);
}

void tc_ui_clear(void) {
    load_blank();
    tc_screen_destroy(s_current);
    s_current = NULL;
}

void tc_ui_show(tc_screen_id_t id, const tc_config_t *config, const tc_asset_store_t *assets, float rotation_deg) {
    tc_ui_clear();
    if (config == NULL || id >= TC_SCREEN_COUNT) {
        return;
    }
    s_current = tc_screen_build(&config->screens[id], config, assets, rotation_deg);
    if (s_current == NULL) {
        ESP_LOGE(TAG, "out of memory building screen %d", (int)id);
        return;
    }
    lv_screen_load(tc_screen_obj(s_current));
}

void tc_ui_refresh(tc_value_fn fn, void *ctx) {
    tc_screen_refresh(s_current, fn, ctx);
}

void tc_ui_highlight(int sector) {
    tc_screen_highlight(s_current, sector);
}
