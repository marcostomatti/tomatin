#include <stdio.h>
#include <string.h>

#include "config_internal.h"
#include "core/binding.h"

#define COORD_MAX 240
#define COORD_DEFAULT 120
#define COLOR_DEFAULT 0xFFFFFFu
#define ID_MAX_CHARS (TC_ID_LEN - 1)

static const char *const SCREEN_NAMES[TC_SCREEN_COUNT] = {"idle", "preset", "running", "ringing", "challenge"};
static const char *const WIDGET_NAMES[] = {"label", "clock", "image", "arc", "sector_ring", "challenge"};
static const char *const FONT_NAMES[] = {"small", "medium", "large"};

/* Index of name in names, or -1. */
static int lookup(const char *const *names, size_t n, const char *name) {
    for (size_t i = 0; i < n; i++) {
        if (strcmp(names[i], name) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* "#RRGGBB" to 0xRRGGBB; false when malformed. */
static bool parse_color(const char *s, uint32_t *out) {
    if (strlen(s) != 7 || s[0] != '#') {
        return false;
    }
    uint32_t value = 0;
    for (int i = 1; i < 7; i++) {
        const int d = hex_digit(s[i]);
        if (d < 0) {
            return false;
        }
        value = (value << 4) | (uint32_t)d;
    }
    *out = value;
    return true;
}

/* Builds "<base>.<field>" into path. */
static const char *field_path(char *path, const char *base, const char *field) {
    snprintf(path, TC_PATH_LEN, "%s.%s", base, field);
    return path;
}

static bool parse_enum(yyjson_val *v, const char *key, const char *base, const char *const *names, size_t n,
                       int def, int *out, tc_config_error_t *err) {
    char path[TC_PATH_LEN];
    char name[TC_ID_LEN];
    if (!cfg_get_str(v, key, field_path(path, base, key), false, ID_MAX_CHARS, names[def], name, err)) {
        return false;
    }
    *out = lookup(names, n, name);
    return (*out >= 0) ? true : cfg_fail(err, path, "unknown value");
}

static bool parse_geometry(yyjson_val *v, const char *base, tc_widget_cfg_t *w, tc_config_error_t *err) {
    char path[TC_PATH_LEN];
    int32_t x, y, wd, ht;
    const bool ok = cfg_get_int(v, "x", field_path(path, base, "x"), 0, COORD_MAX, COORD_DEFAULT, &x, err) &&
                    cfg_get_int(v, "y", field_path(path, base, "y"), 0, COORD_MAX, COORD_DEFAULT, &y, err) &&
                    cfg_get_int(v, "w", field_path(path, base, "w"), 0, COORD_MAX, 0, &wd, err) &&
                    cfg_get_int(v, "h", field_path(path, base, "h"), 0, COORD_MAX, 0, &ht, err);
    if (ok) {
        w->x = (int16_t)x;
        w->y = (int16_t)y;
        w->w = (int16_t)wd;
        w->h = (int16_t)ht;
    }
    return ok;
}

static bool parse_look(yyjson_val *v, const char *base, tc_widget_cfg_t *w, tc_config_error_t *err) {
    char path[TC_PATH_LEN];
    char color[TC_ID_LEN];
    int font = TC_FONT_MEDIUM;
    if (!parse_enum(v, "font", base, FONT_NAMES, 3, TC_FONT_MEDIUM, &font, err) ||
        !cfg_get_str(v, "color", field_path(path, base, "color"), false, ID_MAX_CHARS, "#FFFFFF", color, err)) {
        return false;
    }
    w->font = (tc_font_t)font;
    return parse_color(color, &w->color) ? true : cfg_fail(err, path, "must be #RRGGBB");
}

static bool parse_content(yyjson_val *v, const char *base, const tc_config_t *cfg, tc_widget_cfg_t *w,
                          tc_config_error_t *err) {
    char path[TC_PATH_LEN];
    tc_template_t tpl;
    if (!cfg_get_str(v, "text", field_path(path, base, "text"), false, TC_WIDGET_TEXT_LEN - 1, "", w->text, err)) {
        return false;
    }
    if (tc_template_parse(w->text, &tpl) != TC_TPL_OK) {
        return cfg_fail(err, path, "bad binding: unknown key, unclosed brace or too long");
    }
    const bool needs_asset = (w->type == TC_W_IMAGE);
    if (!cfg_get_str(v, "asset", field_path(path, base, "asset"), needs_asset, ID_MAX_CHARS, "", w->asset, err)) {
        return false;
    }
    if (w->asset[0] != '\0' && tc_config_find_asset(cfg, w->asset) == NULL) {
        return cfg_fail(err, path, "not declared in assets");
    }
    return true;
}

static bool parse_widget(yyjson_val *v, const char *base, const tc_config_t *cfg, tc_widget_cfg_t *w,
                         tc_config_error_t *err) {
    if (!yyjson_is_obj(v)) {
        return cfg_fail(err, base, "widget must be an object");
    }
    char path[TC_PATH_LEN];
    char type[TC_ID_LEN];
    if (!cfg_get_str(v, "widget", field_path(path, base, "widget"), true, ID_MAX_CHARS, "", type, err)) {
        return false;
    }
    const int t = lookup(WIDGET_NAMES, sizeof WIDGET_NAMES / sizeof WIDGET_NAMES[0], type);
    if (t < 0) {
        return cfg_fail(err, path, "unknown widget type");
    }
    w->type = (tc_widget_type_t)t;
    return parse_geometry(v, base, w, err) && parse_look(v, base, w, err) && parse_content(v, base, cfg, w, err);
}

static bool parse_screen(yyjson_val *arr, const char *name, const tc_config_t *cfg, tc_screen_cfg_t *out,
                         tc_config_error_t *err) {
    char path[TC_PATH_LEN];
    snprintf(path, sizeof path, "screens.%s", name);
    if (!yyjson_is_arr(arr) || yyjson_arr_size(arr) > TC_MAX_WIDGETS) {
        return cfg_fail(err, path, "must list at most 24 widgets");
    }
    tc_screen_cfg_t screen = {0};
    size_t idx, max;
    yyjson_val *v;
    yyjson_arr_foreach(arr, idx, max, v) {
        snprintf(path, sizeof path, "screens.%s[%zu]", name, idx);
        if (!parse_widget(v, path, cfg, &screen.widgets[idx], err)) {
            return false;
        }
    }
    screen.count = (uint8_t)yyjson_arr_size(arr);
    *out = screen;
    return true;
}

bool cfg_parse_screens(yyjson_val *screens, tc_config_t *cfg, tc_config_error_t *err) {
    size_t idx, max;
    yyjson_val *key, *val;
    yyjson_obj_foreach(screens, idx, max, key, val) {
        const char *name = yyjson_get_str(key);
        const int id = lookup(SCREEN_NAMES, TC_SCREEN_COUNT, name);
        if (id < 0) {
            char path[TC_PATH_LEN];
            snprintf(path, sizeof path, "screens.%s", name);
            return cfg_fail(err, path, "unknown screen");
        }
        if (!parse_screen(val, name, cfg, &cfg->screens[id], err)) {
            return false;
        }
    }
    return true;
}
