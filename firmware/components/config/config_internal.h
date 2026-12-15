#pragma once
/* Helpers shared by the config parser files. Not part of the public API. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "config/config_model.h"
#include "yyjson.h"

#define TC_PATH_LEN 64

/* Records the error and returns false, so callers can `return cfg_fail(...)`. */
bool cfg_fail(tc_config_error_t *err, const char *path, const char *message);

/* Each reads obj[key]. An absent optional key gives def; an absent required
 * key, a wrong type or an out-of-range value fails with path. */
bool cfg_get_uint(yyjson_val *obj, const char *key, const char *path, bool required,
                  uint32_t min, uint32_t max, uint32_t def, uint32_t *out, tc_config_error_t *err);
bool cfg_get_int(yyjson_val *obj, const char *key, const char *path,
                 int32_t min, int32_t max, int32_t def, int32_t *out, tc_config_error_t *err);
bool cfg_get_float(yyjson_val *obj, const char *key, const char *path,
                   float min, float max, float def, float *out, tc_config_error_t *err);
bool cfg_get_bool(yyjson_val *obj, const char *key, const char *path, bool def, bool *out,
                  tc_config_error_t *err);
/* Copies a string of at most max_len chars; required strings must be non-empty. */
bool cfg_get_str(yyjson_val *obj, const char *key, const char *path, bool required, size_t max_len,
                 const char *def, char *out, tc_config_error_t *err);
/* Fails with path when val is present and not an object. */
bool cfg_optional_obj(yyjson_val *val, const char *path, tc_config_error_t *err);

/* Parses the "screens" object into cfg; assets must already be parsed. */
bool cfg_parse_screens(yyjson_val *screens, tc_config_t *cfg, tc_config_error_t *err);
