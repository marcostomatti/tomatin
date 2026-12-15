#include "config/config_store.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#define PATH_LEN 160
#define CONFIG_DIR "config"
#define ACTIVE_NAME "active.json"
#define TMP_NAME "active.tmp"
#define LAST_GOOD_NAME "last_good.json"

#ifdef TC_HOST_TEST
static int s_fail_after = -1;

void tc_config_store_set_fail_after(int writes) {
    s_fail_after = writes;
}

/* True when the seam says this write must fail. */
static bool seam_fails_write(void) {
    if (s_fail_after < 0) {
        return false;
    }
    if (s_fail_after == 0) {
        return true;
    }
    s_fail_after--;
    return false;
}
#else
static bool seam_fails_write(void) {
    return false;
}
#endif

static bool config_path(const char *root, const char *name, char *out, size_t out_len) {
    const int n = snprintf(out, out_len, "%s/" CONFIG_DIR "%s%s", root, name[0] ? "/" : "", name);
    return n > 0 && (size_t)n < out_len;
}

static tc_store_err_t fail(tc_config_error_t *err, tc_store_err_t code, const char *path, const char *msg) {
    snprintf(err->path, sizeof err->path, "%s", path);
    snprintf(err->message, sizeof err->message, "%s", msg);
    return code;
}

/* Every declared asset must be stored with exactly its declared size. */
static tc_store_err_t check_assets(const tc_config_t *cfg, const tc_asset_store_t *assets, tc_config_error_t *err) {
    for (uint8_t i = 0; i < cfg->asset_count; i++) {
        uint32_t size = 0;
        if (!tc_asset_exists(assets, cfg->assets[i].sha256, &size) || size != cfg->assets[i].size) {
            char path[32];
            snprintf(path, sizeof path, "assets[%u]", (unsigned)i);
            return fail(err, TC_STORE_MISSING_ASSET, path, "asset not stored, or stored with another size");
        }
    }
    return TC_STORE_OK;
}

/* Writes json to path, flushed and synced. Removes the file on failure. */
static bool write_synced(const char *path, const char *json, size_t len) {
    if (seam_fails_write()) {
        return false;
    }
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        return false;
    }
    const bool ok = fwrite(json, 1, len, f) == len && fflush(f) == 0 && fsync(fileno(f)) == 0;
    const bool closed = fclose(f) == 0;
    if (!ok || !closed) {
        unlink(path);
        return false;
    }
    return true;
}

/* active.tmp -> active.json, keeping the old active as last_good. */
static bool swap_in(const char *root) {
    char tmp[PATH_LEN], active[PATH_LEN], last_good[PATH_LEN];
    if (!config_path(root, TMP_NAME, tmp, sizeof tmp) || !config_path(root, ACTIVE_NAME, active, sizeof active) ||
        !config_path(root, LAST_GOOD_NAME, last_good, sizeof last_good)) {
        return false;
    }
    if (rename(active, last_good) != 0 && errno != ENOENT) {
        unlink(tmp);
        return false;
    }
    if (rename(tmp, active) != 0) {
        rename(last_good, active); /* put the previous config back */
        unlink(tmp);
        return false;
    }
    return true;
}

static tc_store_err_t write_and_swap(const char *root, const char *json, size_t len, tc_config_error_t *err) {
    char dir[PATH_LEN], tmp[PATH_LEN];
    if (!config_path(root, "", dir, sizeof dir) || !config_path(root, TMP_NAME, tmp, sizeof tmp)) {
        return fail(err, TC_STORE_IO, "$", "storage path too long");
    }
    if (mkdir(dir, 0755) != 0 && errno != EEXIST) {
        return fail(err, TC_STORE_IO, "$", "cannot create the config directory");
    }
    if (!write_synced(tmp, json, len)) {
        return fail(err, TC_STORE_IO, "$", "cannot write the new config");
    }
    if (!swap_in(root)) {
        return fail(err, TC_STORE_IO, "$", "cannot move the new config into place");
    }
    return TC_STORE_OK;
}

static char *read_file(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return NULL;
    }
    char *buf = malloc(TC_CONFIG_MAX_BYTES + 1);
    const size_t n = (buf != NULL) ? fread(buf, 1, TC_CONFIG_MAX_BYTES + 1, f) : 0;
    fclose(f);
    if (buf == NULL || n == 0 || n > TC_CONFIG_MAX_BYTES) {
        free(buf);
        return NULL;
    }
    *len = n;
    return buf;
}

static tc_config_t *load_file(const char *root, const char *name, tc_config_error_t *err) {
    char path[PATH_LEN];
    size_t len = 0;
    char *json = config_path(root, name, path, sizeof path) ? read_file(path, &len) : NULL;
    if (json == NULL) {
        fail(err, TC_STORE_IO, "$", "config file missing, empty or too large");
        return NULL;
    }
    tc_config_t *cfg = tc_config_parse(json, len, err);
    free(json);
    return cfg;
}

tc_config_t *tc_config_store_load_active(const char *root, tc_config_error_t *err) {
    tc_config_error_t scratch;
    tc_config_error_t *e = (err != NULL) ? err : &scratch;
    tc_config_t *cfg = load_file(root, ACTIVE_NAME, e);
    return (cfg != NULL) ? cfg : load_file(root, LAST_GOOD_NAME, e);
}

/* GC keeping whatever active.json and last_good.json now hold. */
static tc_store_err_t collect_assets(const char *root, const tc_asset_store_t *assets, tc_config_t *active,
                                     tc_config_error_t *err) {
    tc_config_error_t ignored;
    tc_config_t *last_good = load_file(root, LAST_GOOD_NAME, &ignored);
    const tc_config_t *keep[2] = {active, last_good};
    const int deleted = tc_asset_gc(assets, keep, (last_good != NULL) ? 2 : 1);
    tc_config_free(last_good);
    return (deleted < 0) ? fail(err, TC_STORE_IO, "$", "asset cleanup failed") : TC_STORE_OK;
}

tc_store_err_t tc_config_store_apply(const char *root, const tc_asset_store_t *assets, const char *json, size_t len,
                                     tc_config_error_t *err) {
    tc_config_error_t scratch;
    tc_config_error_t *e = (err != NULL) ? err : &scratch;
    *e = (tc_config_error_t){0};
    tc_config_t *cfg = tc_config_parse(json, len, e);
    if (cfg == NULL) {
        return TC_STORE_INVALID;
    }
    tc_store_err_t r = check_assets(cfg, assets, e);
    if (r == TC_STORE_OK) {
        r = write_and_swap(root, json, len, e);
    }
    if (r == TC_STORE_OK) {
        r = collect_assets(root, assets, cfg, e);
    }
    tc_config_free(cfg);
    return r;
}
