#pragma once
/* Shared between screen.c and widgets.c. */
#include "ui/screen.h"
#include "ui/sector_ring.h"

#define TC_IMAGE_SRC_LEN 96

typedef struct {
    lv_obj_t *label;
    tc_template_t tpl;
} tc_bound_label_t;

struct tc_screen {
    lv_obj_t *obj;
    lv_obj_t *root;
    lv_obj_t *ring;
    tc_bound_label_t labels[TC_MAX_WIDGETS];
    uint8_t label_count;
    char image_srcs[TC_MAX_WIDGETS][TC_IMAGE_SRC_LEN];
    uint8_t image_count;
};

/* Creates one widget under s->root; false when the widget is skipped. */
bool tc_widget_create(tc_screen_t *s, const tc_widget_cfg_t *w, const tc_config_t *config,
                      const tc_asset_store_t *assets);
