#pragma once
/* SHA-256 as 64 lowercase hex characters; the asset store's tc_hash_fn. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

bool board_sha256_hex(const uint8_t *data, size_t len, char out_hex[65]);
