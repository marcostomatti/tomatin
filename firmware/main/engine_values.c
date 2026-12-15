#include "engine_values.h"

#include <stdio.h>
#include <string.h>

#define SECONDS_PER_MINUTE 60u

static bool copy_label(const tc_config_t *cfg, int face, char *buf, size_t len) {
    if (face < 0 || face >= cfg->face_count) {
        return false;
    }
    snprintf(buf, len, "%s", cfg->faces[face].label);
    return true;
}

static bool duration_mmss(const tc_config_t *cfg, int face, char *buf, size_t len) {
    if (face < 0 || face >= cfg->face_count || cfg->faces[face].action.type != TC_ACTION_TIMER) {
        return false;
    }
    const uint32_t s = cfg->faces[face].action.duration_s;
    snprintf(buf, len, "%02u:%02u", (unsigned)(s / SECONDS_PER_MINUTE), (unsigned)(s % SECONDS_PER_MINUTE));
    return true;
}

bool tc_values_get(const char *key, char *buf, size_t len, void *ctx) {
    const tc_values_t *v = ctx;
    if (strcmp(key, "face.label") == 0) {
        return copy_label(v->cfg, v->face, buf, len);
    }
    if (strcmp(key, "preset.label") == 0) {
        return copy_label(v->cfg, v->preset, buf, len);
    }
    if (strcmp(key, "preset.duration") == 0) {
        return duration_mmss(v->cfg, v->preset, buf, len);
    }
    return false;
}
