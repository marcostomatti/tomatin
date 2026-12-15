#include <math.h>
#include <stdio.h>
#include <string.h>

#include "config_internal.h"

bool cfg_fail(tc_config_error_t *err, const char *path, const char *message) {
    snprintf(err->path, sizeof err->path, "%s", path);
    snprintf(err->message, sizeof err->message, "%s", message);
    return false;
}

/* Reads an integral number in [min, max]; *present tells whether key exists. */
static bool get_integral(yyjson_val *obj, const char *key, const char *path, double min, double max,
                         double *out, bool *present, tc_config_error_t *err) {
    yyjson_val *v = yyjson_obj_get(obj, key);
    *present = (v != NULL);
    if (v == NULL) {
        return true;
    }
    if (!yyjson_is_num(v)) {
        return cfg_fail(err, path, "must be a number");
    }
    const double d = yyjson_get_num(v);
    if (floor(d) != d) {
        return cfg_fail(err, path, "must be a whole number");
    }
    if (d < min || d > max) {
        return cfg_fail(err, path, "out of range");
    }
    *out = d;
    return true;
}

bool cfg_get_uint(yyjson_val *obj, const char *key, const char *path, bool required,
                  uint32_t min, uint32_t max, uint32_t def, uint32_t *out, tc_config_error_t *err) {
    double d = def;
    bool present = false;
    if (!get_integral(obj, key, path, min, max, &d, &present, err)) {
        return false;
    }
    if (!present && required) {
        return cfg_fail(err, path, "required");
    }
    *out = present ? (uint32_t)d : def;
    return true;
}

bool cfg_get_int(yyjson_val *obj, const char *key, const char *path,
                 int32_t min, int32_t max, int32_t def, int32_t *out, tc_config_error_t *err) {
    double d = def;
    bool present = false;
    if (!get_integral(obj, key, path, min, max, &d, &present, err)) {
        return false;
    }
    *out = present ? (int32_t)d : def;
    return true;
}

bool cfg_get_float(yyjson_val *obj, const char *key, const char *path,
                   float min, float max, float def, float *out, tc_config_error_t *err) {
    yyjson_val *v = yyjson_obj_get(obj, key);
    if (v == NULL) {
        *out = def;
        return true;
    }
    if (!yyjson_is_num(v)) {
        return cfg_fail(err, path, "must be a number");
    }
    const double d = yyjson_get_num(v);
    if (d < min || d > max) {
        return cfg_fail(err, path, "out of range");
    }
    *out = (float)d;
    return true;
}

bool cfg_get_bool(yyjson_val *obj, const char *key, const char *path, bool def, bool *out,
                  tc_config_error_t *err) {
    yyjson_val *v = yyjson_obj_get(obj, key);
    if (v == NULL) {
        *out = def;
        return true;
    }
    if (!yyjson_is_bool(v)) {
        return cfg_fail(err, path, "must be true or false");
    }
    *out = yyjson_get_bool(v);
    return true;
}

bool cfg_get_str(yyjson_val *obj, const char *key, const char *path, bool required, size_t max_len,
                 const char *def, char *out, tc_config_error_t *err) {
    yyjson_val *v = yyjson_obj_get(obj, key);
    if (v == NULL) {
        if (required) {
            return cfg_fail(err, path, "required");
        }
        snprintf(out, max_len + 1, "%s", def);
        return true;
    }
    if (!yyjson_is_str(v)) {
        return cfg_fail(err, path, "must be a string");
    }
    const size_t len = yyjson_get_len(v);
    if (len > max_len) {
        return cfg_fail(err, path, "too long");
    }
    if (required && len == 0) {
        return cfg_fail(err, path, "must not be empty");
    }
    memcpy(out, yyjson_get_str(v), len);
    out[len] = '\0';
    return true;
}

bool cfg_optional_obj(yyjson_val *val, const char *path, tc_config_error_t *err) {
    if (val != NULL && !yyjson_is_obj(val)) {
        return cfg_fail(err, path, "must be an object");
    }
    return true;
}
