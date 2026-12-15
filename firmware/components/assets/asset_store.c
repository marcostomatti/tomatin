#include "assets/asset_store.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define PATH_LEN 160
#define DIR_NAME "assets"
#define BIN_EXT ".bin"
#define TMP_EXT ".tmp"
#define EXT_LEN 4
#define NAME_LEN (TC_SHA256_HEX_LEN + EXT_LEN)
/* GC collects names first and deletes after closedir, so it never unlinks
 * while iterating; more files than this are handled in further rounds. */
#define GC_BATCH 32

/* Only 64 lowercase hex characters may become a file name: no path tricks. */
static bool is_sha_hex(const char *sha) {
    if (sha == NULL || strlen(sha) != TC_SHA256_HEX_LEN) {
        return false;
    }
    for (const char *p = sha; *p != '\0'; p++) {
        if (!((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f'))) {
            return false;
        }
    }
    return true;
}

static bool dir_path(const tc_asset_store_t *s, char *out, size_t out_len) {
    const int n = snprintf(out, out_len, "%s/" DIR_NAME, s->root);
    return n > 0 && (size_t)n < out_len;
}

static bool file_path(const tc_asset_store_t *s, const char *sha, const char *ext, char *out, size_t out_len) {
    if (!is_sha_hex(sha)) {
        return false;
    }
    const int n = snprintf(out, out_len, "%s/" DIR_NAME "/%s%s", s->root, sha, ext);
    return n > 0 && (size_t)n < out_len;
}

bool tc_asset_path(const tc_asset_store_t *s, const char *sha256, char *out, size_t out_len) {
    return file_path(s, sha256, BIN_EXT, out, out_len);
}

bool tc_asset_exists(const tc_asset_store_t *s, const char *sha256, uint32_t *size_out) {
    char path[PATH_LEN];
    struct stat st;
    if (!tc_asset_path(s, sha256, path, sizeof path) || stat(path, &st) != 0 || !S_ISREG(st.st_mode)) {
        return false;
    }
    if (size_out != NULL) {
        *size_out = (uint32_t)st.st_size;
    }
    return true;
}

static bool has_ext(const char *name, const char *ext) {
    return strlen(name) == NAME_LEN && strcmp(name + TC_SHA256_HEX_LEN, ext) == 0;
}

uint32_t tc_asset_used_bytes(const tc_asset_store_t *s) {
    char dir[PATH_LEN];
    if (!dir_path(s, dir, sizeof dir)) {
        return 0;
    }
    DIR *d = opendir(dir);
    if (d == NULL) {
        return 0;
    }
    uint32_t total = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        char path[PATH_LEN];
        struct stat st;
        const int n = snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        if (has_ext(e->d_name, BIN_EXT) && n > 0 && (size_t)n < sizeof path && stat(path, &st) == 0) {
            total += (uint32_t)st.st_size;
        }
    }
    closedir(d);
    return total;
}

static bool ensure_dir(const tc_asset_store_t *s) {
    char dir[PATH_LEN];
    if (!dir_path(s, dir, sizeof dir)) {
        return false;
    }
    return mkdir(dir, 0755) == 0 || errno == EEXIST;
}

/* Writes data to tmp, then renames it into place. Removes tmp on failure. */
static bool write_atomic(const char *tmp, const char *final_path, const uint8_t *data, size_t len) {
    FILE *f = fopen(tmp, "wb");
    if (f == NULL) {
        return false;
    }
    const bool written = fwrite(data, 1, len, f) == len;
    const bool closed = fclose(f) == 0;
    if (!written || !closed || rename(tmp, final_path) != 0) {
        unlink(tmp);
        return false;
    }
    return true;
}

tc_asset_err_t tc_asset_put(const tc_asset_store_t *s, const char *sha256, const uint8_t *data, size_t len) {
    char final_path[PATH_LEN];
    char tmp[PATH_LEN];
    char actual[TC_SHA256_HEX_LEN + 1];
    if (!file_path(s, sha256, BIN_EXT, final_path, sizeof final_path) ||
        !file_path(s, sha256, TMP_EXT, tmp, sizeof tmp)) {
        return TC_ASSET_HASH_MISMATCH;
    }
    if (len > s->max_asset_bytes) {
        return TC_ASSET_TOO_BIG;
    }
    if (data == NULL || s->hash == NULL || !s->hash(data, len, actual) || strcmp(actual, sha256) != 0) {
        return TC_ASSET_HASH_MISMATCH;
    }
    if (tc_asset_exists(s, sha256, NULL)) {
        return TC_ASSET_OK;
    }
    if ((uint64_t)tc_asset_used_bytes(s) + len > s->quota_bytes) {
        return TC_ASSET_QUOTA;
    }
    if (!ensure_dir(s) || !write_atomic(tmp, final_path, data, len)) {
        return TC_ASSET_IO;
    }
    return TC_ASSET_OK;
}

static bool is_referenced(const char *sha, const tc_config_t *const *keep, size_t keep_count) {
    for (size_t c = 0; c < keep_count; c++) {
        for (uint8_t a = 0; keep[c] != NULL && a < keep[c]->asset_count; a++) {
            if (strcmp(keep[c]->assets[a].sha256, sha) == 0) {
                return true;
            }
        }
    }
    return false;
}

/* True when the directory entry should be deleted by GC. */
static bool is_garbage(const char *name, const tc_config_t *const *keep, size_t keep_count) {
    if (has_ext(name, TMP_EXT)) {
        return true;
    }
    if (!has_ext(name, BIN_EXT)) {
        return false; /* not ours: leave it alone */
    }
    char sha[TC_SHA256_HEX_LEN + 1];
    memcpy(sha, name, TC_SHA256_HEX_LEN);
    sha[TC_SHA256_HEX_LEN] = '\0';
    return !is_referenced(sha, keep, keep_count);
}

/* One round: returns files deleted (up to GC_BATCH), -1 on error. */
static int gc_round(const char *dir, const tc_config_t *const *keep, size_t keep_count) {
    char names[GC_BATCH][NAME_LEN + 1];
    int found = 0;
    DIR *d = opendir(dir);
    if (d == NULL) {
        return (errno == ENOENT) ? 0 : -1;
    }
    struct dirent *e;
    while (found < GC_BATCH && (e = readdir(d)) != NULL) {
        if (is_garbage(e->d_name, keep, keep_count)) {
            /* is_garbage only accepts names exactly NAME_LEN long. */
            memcpy(names[found], e->d_name, NAME_LEN);
            names[found][NAME_LEN] = '\0';
            found++;
        }
    }
    closedir(d);
    for (int i = 0; i < found; i++) {
        char path[PATH_LEN];
        const int n = snprintf(path, sizeof path, "%s/%s", dir, names[i]);
        if (n <= 0 || (size_t)n >= sizeof path || unlink(path) != 0) {
            return -1;
        }
    }
    return found;
}

int tc_asset_gc(const tc_asset_store_t *s, const tc_config_t *const *keep, size_t keep_count) {
    char dir[PATH_LEN];
    if (!dir_path(s, dir, sizeof dir)) {
        return -1;
    }
    int total = 0;
    int round;
    do {
        round = gc_round(dir, keep, keep_count);
        if (round < 0) {
            return -1;
        }
        total += round;
    } while (round == GC_BATCH);
    return total;
}
