#pragma once
/* Text templates with live values: "{alarm.since} ago". Keys come from a
 * fixed list the engine publishes; anything else is rejected when the config
 * is validated, so rendering never meets an unknown key. */
#include <stdbool.h>
#include <stddef.h>

#define TC_TPL_MAX_SEGMENTS 8
#define TC_TPL_SEG_LEN 48
#define TC_TPL_MISSING "--"

typedef enum { TC_SEG_TEXT, TC_SEG_KEY } tc_seg_kind_t;

typedef struct {
    tc_seg_kind_t kind;
    char text[TC_TPL_SEG_LEN]; /* literal text, or the key name */
} tc_seg_t;

typedef struct {
    tc_seg_t seg[TC_TPL_MAX_SEGMENTS];
    int count;
} tc_template_t;

typedef enum { TC_TPL_OK, TC_TPL_UNCLOSED, TC_TPL_UNKNOWN_KEY, TC_TPL_TOO_LONG } tc_tpl_err_t;

tc_tpl_err_t tc_template_parse(const char *src, tc_template_t *out);
bool tc_binding_key_known(const char *key);

/* Writes the value for key into buf (NUL-terminated); false when it has none. */
typedef bool (*tc_value_fn)(const char *key, char *buf, size_t len, void *ctx);

/* Renders into out, always NUL-terminated and truncated to fit. A key whose
 * value function returns false renders as TC_TPL_MISSING. Returns the length
 * written, without the NUL. */
size_t tc_template_render(const tc_template_t *t, tc_value_fn fn, void *ctx, char *out, size_t out_len);
