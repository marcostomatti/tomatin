#pragma once
/* Images and other assets, stored under <root>/assets/<sha256>.bin. Configs
 * refer to them by id and hash; anything no kept config refers to is deleted
 * by tc_asset_gc, so storage returns to its baseline. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "config/config_model.h"

#define TC_ASSET_ROOT_LEN 64
#define TC_ASSET_DEFAULT_QUOTA_BYTES (2u * 1024u * 1024u)

typedef bool (*tc_hash_fn)(const uint8_t *data, size_t len, char out_hex[TC_SHA256_HEX_LEN + 1]);

typedef struct {
    char root[TC_ASSET_ROOT_LEN];   /* e.g. "/storage" */
    uint32_t max_asset_bytes;       /* TC_ASSET_MAX_BYTES on the device */
    uint32_t quota_bytes;           /* TC_ASSET_DEFAULT_QUOTA_BYTES on the device */
    tc_hash_fn hash;
} tc_asset_store_t;

typedef enum { TC_ASSET_OK, TC_ASSET_HASH_MISMATCH, TC_ASSET_TOO_BIG, TC_ASSET_QUOTA, TC_ASSET_IO } tc_asset_err_t;

/* Verifies the hash, then writes <sha>.tmp and renames it to <sha>.bin.
 * Putting a hash that is already stored is OK and writes nothing. */
tc_asset_err_t tc_asset_put(const tc_asset_store_t *s, const char *sha256, const uint8_t *data, size_t len);
bool tc_asset_exists(const tc_asset_store_t *s, const char *sha256, uint32_t *size_out);
bool tc_asset_path(const tc_asset_store_t *s, const char *sha256, char *out, size_t out_len);
/* Total size of stored .bin files. */
uint32_t tc_asset_used_bytes(const tc_asset_store_t *s);
/* Deletes every .bin not referenced by a kept config, and every .tmp left by
 * an interrupted put. Returns the number of files deleted, or -1 on I/O error. */
int tc_asset_gc(const tc_asset_store_t *s, const tc_config_t *const *keep, size_t keep_count);
