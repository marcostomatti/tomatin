#pragma once
/* Stores the active config under <root>/config/ with a last-good copy for
 * rollback, and cleans up assets no kept config refers to. */
#include <stddef.h>
#include "assets/asset_store.h"
#include "config/config_model.h"

typedef enum { TC_STORE_OK, TC_STORE_INVALID, TC_STORE_MISSING_ASSET, TC_STORE_IO } tc_store_err_t;

/* Validates json, checks every declared asset is stored with its declared
 * size, then writes active.tmp (flushed and synced), moves active.json to
 * last_good.json, moves active.tmp to active.json, and runs asset GC keeping
 * the active and last-good configs. On any failure the previous active
 * config stays in place. */
tc_store_err_t tc_config_store_apply(const char *root, const tc_asset_store_t *assets, const char *json, size_t len,
                                     tc_config_error_t *err);

/* Loads active.json, or last_good.json when active is missing or invalid.
 * NULL when neither loads; free the result with tc_config_free. */
tc_config_t *tc_config_store_load_active(const char *root, tc_config_error_t *err);

#ifdef TC_HOST_TEST
/* Test seam: after `writes` successful file writes the next one fails.
 * A negative value turns the seam off. */
void tc_config_store_set_fail_after(int writes);
#endif
