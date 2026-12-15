#include "core/binding.h"

#include <string.h>

static const char *const KNOWN_KEYS[] = {
    "time.hm",         "face.label",  "preset.label", "preset.duration",
    "timer.remaining", "timer.count", "alarm.since",  "alarm.count",
};

bool tc_binding_key_known(const char *key) {
    for (size_t i = 0; i < sizeof KNOWN_KEYS / sizeof KNOWN_KEYS[0]; i++) {
        if (strcmp(key, KNOWN_KEYS[i]) == 0) {
            return true;
        }
    }
    return false;
}

/* Appends a segment of len bytes from src. */
static tc_tpl_err_t add_segment(tc_template_t *t, tc_seg_kind_t kind, const char *src, size_t len) {
    if (t->count >= TC_TPL_MAX_SEGMENTS || len >= TC_TPL_SEG_LEN) {
        return TC_TPL_TOO_LONG;
    }
    tc_seg_t *seg = &t->seg[t->count];
    seg->kind = kind;
    memcpy(seg->text, src, len);
    seg->text[len] = '\0';
    if (kind == TC_SEG_KEY && !tc_binding_key_known(seg->text)) {
        return TC_TPL_UNKNOWN_KEY;
    }
    t->count++;
    return TC_TPL_OK;
}

tc_tpl_err_t tc_template_parse(const char *src, tc_template_t *out) {
    tc_template_t t = {0};
    const char *p = src;
    while (*p != '\0') {
        tc_tpl_err_t err;
        if (*p == '{') {
            const char *close = strchr(p + 1, '}');
            if (close == NULL) {
                return TC_TPL_UNCLOSED;
            }
            err = add_segment(&t, TC_SEG_KEY, p + 1, (size_t)(close - p - 1));
            p = close + 1;
        } else {
            const char *open = strchr(p, '{');
            const size_t len = (open != NULL) ? (size_t)(open - p) : strlen(p);
            err = add_segment(&t, TC_SEG_TEXT, p, len);
            p += len;
        }
        if (err != TC_TPL_OK) {
            return err;
        }
    }
    *out = t;
    return TC_TPL_OK;
}

/* Copies as much of s as fits after pos; returns the new position. */
static size_t append(char *out, size_t out_len, size_t pos, const char *s) {
    while (*s != '\0' && pos + 1 < out_len) {
        out[pos++] = *s++;
    }
    out[pos] = '\0';
    return pos;
}

size_t tc_template_render(const tc_template_t *t, tc_value_fn fn, void *ctx, char *out, size_t out_len) {
    if (out == NULL || out_len == 0) {
        return 0;
    }
    out[0] = '\0';
    size_t pos = 0;
    for (int i = 0; i < t->count; i++) {
        const tc_seg_t *seg = &t->seg[i];
        if (seg->kind == TC_SEG_TEXT) {
            pos = append(out, out_len, pos, seg->text);
            continue;
        }
        char value[TC_TPL_SEG_LEN] = {0};
        const bool has_value = (fn != NULL) && fn(seg->text, value, sizeof value, ctx);
        pos = append(out, out_len, pos, has_value ? value : TC_TPL_MISSING);
    }
    return pos;
}
