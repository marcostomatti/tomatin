#pragma once
/* The value provider behind {key} bindings. */
#include <stdbool.h>
#include <stddef.h>
#include "config/config_model.h"

typedef struct {
    const tc_config_t *cfg;
    int face;   /* stable face index, or -1 */
    int preset; /* face whose preset is shown, or -1 */
} tc_values_t;

/* tc_value_fn: face.label, preset.label and preset.duration (mm:ss). Timer,
 * alarm and clock keys return false until those features exist. */
bool tc_values_get(const char *key, char *buf, size_t len, void *ctx);
