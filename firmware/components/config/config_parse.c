#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config/config_model.h"
#include "config_internal.h"
#include "core/tilt.h"

#define MAX_TIMER_S 86400u
#define ID_MAX_CHARS (TC_ID_LEN - 1)

static bool parse_action(yyjson_val *action, size_t i, tc_face_cfg_t *face, tc_config_error_t *err) {
    char path[TC_PATH_LEN];
    snprintf(path, sizeof path, "faces[%zu].action", i);
    if (!cfg_optional_obj(action, path, err)) {
        return false;
    }
    if (action == NULL) {
        face->action = (tc_action_t){TC_ACTION_NONE, 0};
        return true;
    }
    char type[TC_ID_LEN];
    snprintf(path, sizeof path, "faces[%zu].action.type", i);
    if (!cfg_get_str(action, "type", path, true, ID_MAX_CHARS, "", type, err)) {
        return false;
    }
    if (strcmp(type, "timer") != 0) {
        return cfg_fail(err, path, "unknown action type");
    }
    face->action.type = TC_ACTION_TIMER;
    snprintf(path, sizeof path, "faces[%zu].action.duration_s", i);
    return cfg_get_uint(action, "duration_s", path, true, 1, MAX_TIMER_S, 0, &face->action.duration_s, err);
}

static bool parse_face(yyjson_val *v, size_t i, tc_config_t *cfg, tc_config_error_t *err) {
    char path[TC_PATH_LEN];
    tc_face_cfg_t face = {0};
    snprintf(path, sizeof path, "faces[%zu]", i);
    if (!yyjson_is_obj(v)) {
        return cfg_fail(err, path, "must be an object");
    }
    snprintf(path, sizeof path, "faces[%zu].id", i);
    if (!cfg_get_str(v, "id", path, true, ID_MAX_CHARS, "", face.id, err)) {
        return false;
    }
    for (size_t j = 0; j < i; j++) {
        if (strcmp(cfg->faces[j].id, face.id) == 0) {
            return cfg_fail(err, path, "duplicate face id");
        }
    }
    snprintf(path, sizeof path, "faces[%zu].label", i);
    if (!cfg_get_str(v, "label", path, false, ID_MAX_CHARS, "", face.label, err) ||
        !parse_action(yyjson_obj_get(v, "action"), i, &face, err)) {
        return false;
    }
    cfg->faces[i] = face;
    return true;
}

static bool parse_faces(yyjson_val *root, tc_config_t *cfg, tc_config_error_t *err) {
    yyjson_val *arr = yyjson_obj_get(root, "faces");
    const size_t n = yyjson_arr_size(arr);
    if (!yyjson_is_arr(arr) || n == 0 || n > TC_MAX_FACES) {
        return cfg_fail(err, "faces", "must list 1 to 20 faces");
    }
    size_t idx, max;
    yyjson_val *v;
    yyjson_arr_foreach(arr, idx, max, v) {
        if (!parse_face(v, idx, cfg, err)) {
            return false;
        }
    }
    cfg->face_count = (uint8_t)n;

    char home[TC_ID_LEN];
    if (!cfg_get_str(root, "home_face", "home_face", true, ID_MAX_CHARS, "", home, err)) {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        if (strcmp(cfg->faces[i].id, home) == 0) {
            cfg->home_face = (uint8_t)i;
            return true;
        }
    }
    return cfg_fail(err, "home_face", "is not a face id");
}

static bool parse_input(yyjson_val *root, tc_input_cfg_t *in, tc_config_error_t *err) {
    yyjson_val *o = yyjson_obj_get(root, "input");
    if (!cfg_optional_obj(o, "input", err)) {
        return false;
    }
    return cfg_get_float(o, "tilt_threshold_deg", "input.tilt_threshold_deg", 5, TC_TILT_THRESHOLD_MAX_DEG, 15, &in->tilt_threshold_deg, err) &&
           cfg_get_uint(o, "tilt_dwell_ms", "input.tilt_dwell_ms", false, 100, 5000, 500, &in->tilt_dwell_ms, err) &&
           cfg_get_float(o, "sector_offset_deg", "input.sector_offset_deg", 0, 359, 0, &in->sector_offset_deg, err) &&
           cfg_get_bool(o, "sector_mirror", "input.sector_mirror", false, &in->sector_mirror, err) &&
           cfg_get_uint(o, "arming_ms", "input.arming_ms", false, 500, 10000, 2000, &in->arming_ms, err) &&
           cfg_get_uint(o, "long_press_ms", "input.long_press_ms", false, 300, 5000, 1000, &in->long_press_ms, err) &&
           cfg_get_float(o, "face_window_deg", "input.face_window_deg", 10, 30, 25, &in->face_window_deg, err) &&
           cfg_get_uint(o, "face_settle_ms", "input.face_settle_ms", false, 100, 2000, 300, &in->face_settle_ms, err);
}

static bool parse_alarm(yyjson_val *root, tc_alarm_cfg_t *al, tc_config_error_t *err) {
    yyjson_val *o = yyjson_obj_get(root, "alarm");
    if (!cfg_optional_obj(o, "alarm", err) ||
        !cfg_get_uint(o, "idle_timeout_s", "alarm.idle_timeout_s", false, 5, 600, 20, &al->idle_timeout_s, err)) {
        return false;
    }
    yyjson_val *ch = yyjson_obj_get(o, "challenge");
    uint32_t rounds = 3;
    if (!cfg_optional_obj(ch, "alarm.challenge", err) ||
        !cfg_get_str(ch, "type", "alarm.challenge.type", false, ID_MAX_CHARS, "simon", al->challenge, err) ||
        !cfg_get_uint(ch, "rounds", "alarm.challenge.rounds", false, 1, 10, 3, &rounds, err)) {
        return false;
    }
    al->rounds = (uint8_t)rounds;
    const char *known[] = {"safe", "simon", "choice"};
    for (size_t i = 0; i < sizeof known / sizeof known[0]; i++) {
        if (strcmp(al->challenge, known[i]) == 0) {
            return true;
        }
    }
    return cfg_fail(err, "alarm.challenge.type", "unknown challenge type");
}

static bool is_sha256_hex(const char *s) {
    if (strlen(s) != TC_SHA256_HEX_LEN) {
        return false;
    }
    for (const char *p = s; *p != '\0'; p++) {
        if (!((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f'))) {
            return false;
        }
    }
    return true;
}

static bool parse_asset(yyjson_val *v, size_t i, tc_config_t *cfg, tc_config_error_t *err) {
    char path[TC_PATH_LEN];
    tc_asset_ref_t a = {0};
    snprintf(path, sizeof path, "assets[%zu].id", i);
    if (!yyjson_is_obj(v) || !cfg_get_str(v, "id", path, true, ID_MAX_CHARS, "", a.id, err)) {
        return yyjson_is_obj(v) ? false : cfg_fail(err, path, "asset must be an object");
    }
    if (tc_config_find_asset(cfg, a.id) != NULL) {
        return cfg_fail(err, path, "duplicate asset id");
    }
    snprintf(path, sizeof path, "assets[%zu].sha256", i);
    if (!cfg_get_str(v, "sha256", path, true, TC_SHA256_HEX_LEN, "", a.sha256, err)) {
        return false;
    }
    if (!is_sha256_hex(a.sha256)) {
        return cfg_fail(err, path, "must be 64 lowercase hex characters");
    }
    snprintf(path, sizeof path, "assets[%zu].size", i);
    if (!cfg_get_uint(v, "size", path, true, 1, TC_ASSET_MAX_BYTES, 0, &a.size, err)) {
        return false;
    }
    cfg->assets[cfg->asset_count++] = a;
    return true;
}

static bool parse_assets(yyjson_val *root, tc_config_t *cfg, tc_config_error_t *err) {
    yyjson_val *arr = yyjson_obj_get(root, "assets");
    if (arr == NULL) {
        return true;
    }
    if (!yyjson_is_arr(arr) || yyjson_arr_size(arr) > TC_MAX_ASSETS) {
        return cfg_fail(err, "assets", "must list at most 16 assets");
    }
    size_t idx, max;
    yyjson_val *v;
    yyjson_arr_foreach(arr, idx, max, v) {
        if (!parse_asset(v, idx, cfg, err)) {
            return false;
        }
    }
    return true;
}

static bool parse_mode(yyjson_val *root, tc_config_t *cfg, tc_config_error_t *err) {
    char mode[TC_ID_LEN];
    if (!cfg_get_str(root, "mode", "mode", false, ID_MAX_CHARS, "standalone", mode, err)) {
        return false;
    }
    if (strcmp(mode, "standalone") == 0 || strcmp(mode, "tethered") == 0) {
        cfg->mode = (mode[0] == 's') ? TC_MODE_STANDALONE : TC_MODE_TETHERED;
        return true;
    }
    return cfg_fail(err, "mode", "must be standalone or tethered");
}

static bool parse_document(yyjson_val *root, tc_config_t *cfg, tc_config_error_t *err) {
    uint32_t version = 0;
    if (!cfg_get_uint(root, "schema_version", "schema_version", true, TC_CONFIG_SCHEMA_VERSION,
                      TC_CONFIG_SCHEMA_VERSION, 0, &version, err)) {
        return false;
    }
    cfg->schema_version = (uint16_t)version;
    yyjson_val *screens = yyjson_obj_get(root, "screens");
    return parse_mode(root, cfg, err) && parse_faces(root, cfg, err) && parse_input(root, &cfg->input, err) &&
           parse_alarm(root, &cfg->alarm, err) && parse_assets(root, cfg, err) &&
           cfg_optional_obj(screens, "screens", err) && cfg_parse_screens(screens, cfg, err);
}

tc_config_t *tc_config_parse(const char *json, size_t len, tc_config_error_t *err) {
    tc_config_error_t scratch;
    tc_config_error_t *e = (err != NULL) ? err : &scratch;
    *e = (tc_config_error_t){0};
    if (json == NULL || len == 0 || len > TC_CONFIG_MAX_BYTES) {
        cfg_fail(e, "$", (json == NULL || len == 0) ? "empty config" : "config larger than 65536 bytes");
        return NULL;
    }
    yyjson_read_err rerr;
    yyjson_doc *doc = yyjson_read_opts((char *)json, len, YYJSON_READ_NOFLAG, NULL, &rerr);
    if (doc == NULL) {
        snprintf(e->path, sizeof e->path, "$");
        snprintf(e->message, sizeof e->message, "malformed JSON at byte %zu: %s", rerr.pos, rerr.msg);
        return NULL;
    }
    yyjson_val *root = yyjson_doc_get_root(doc);
    tc_config_t *cfg = calloc(1, sizeof *cfg);
    bool ok = (cfg != NULL) ? true : cfg_fail(e, "$", "out of memory");
    ok = ok && (yyjson_is_obj(root) ? true : cfg_fail(e, "$", "top level must be an object"));
    ok = ok && parse_document(root, cfg, e);
    yyjson_doc_free(doc);
    if (!ok) {
        free(cfg);
        return NULL;
    }
    return cfg;
}

void tc_config_free(tc_config_t *cfg) {
    free(cfg);
}

const tc_asset_ref_t *tc_config_find_asset(const tc_config_t *cfg, const char *id) {
    for (uint8_t i = 0; cfg != NULL && i < cfg->asset_count; i++) {
        if (strcmp(cfg->assets[i].id, id) == 0) {
            return &cfg->assets[i];
        }
    }
    return NULL;
}
