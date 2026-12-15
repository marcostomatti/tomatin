#include "board/sha256.h"

#include "psa/crypto.h"

#define SHA256_BYTES 32

bool board_sha256_hex(const uint8_t *data, size_t len, char out_hex[65]) {
    static const char HEX[] = "0123456789abcdef";
    uint8_t digest[SHA256_BYTES];
    size_t digest_len = 0;
    if (psa_crypto_init() != PSA_SUCCESS ||
        psa_hash_compute(PSA_ALG_SHA_256, data, len, digest, sizeof digest, &digest_len) != PSA_SUCCESS ||
        digest_len != SHA256_BYTES) {
        return false;
    }
    for (size_t i = 0; i < SHA256_BYTES; i++) {
        out_hex[2 * i] = HEX[digest[i] >> 4];
        out_hex[2 * i + 1] = HEX[digest[i] & 0x0F];
    }
    out_hex[2 * SHA256_BYTES] = '\0';
    return true;
}
