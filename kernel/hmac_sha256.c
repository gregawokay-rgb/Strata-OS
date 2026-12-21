#include <stddef.h>
#include <stdint.h>
#include "sha256.h"

#define HMAC_SHA256_BLOCK_SIZE  64U
#define HMAC_SHA256_DIGEST_SIZE 32U
#define TLS12_PRF_SEED_MAX      256U

static void zero_bytes(uint8_t *dst, size_t len) {
    size_t i;
    for (i = 0U; i < len; i++) {
        dst[i] = 0U;
    }
}

static void copy_bytes(uint8_t *dst, const uint8_t *src, size_t len) {
    size_t i;
    for (i = 0U; i < len; i++) {
        dst[i] = src[i];
    }
}

static size_t cstr_len_local(const char *s) {
    size_t n = 0U;
    if (!s) {
        return 0U;
    }
    while (s[n] != '\0') {
        n++;
    }
    return n;
}

void hmac_sha256(const uint8_t *key, size_t key_len,
                 const uint8_t *data, size_t data_len,
                 uint8_t out[32]) {
    uint8_t key_block[HMAC_SHA256_BLOCK_SIZE];
    uint8_t pad[HMAC_SHA256_BLOCK_SIZE];
    uint8_t inner_hash[HMAC_SHA256_DIGEST_SIZE];
    sha256_ctx_t ctx;
    size_t i;

    if (!out || (!key && key_len > 0U) || (!data && data_len > 0U)) {
        return;
    }

    zero_bytes(key_block, sizeof(key_block));

    if (key_len > HMAC_SHA256_BLOCK_SIZE) {
        sha256_digest(key, key_len, key_block);
    } else if (key_len > 0U) {
        copy_bytes(key_block, key, key_len);
    }

    /* Inner hash: H((K' ^ ipad) || data) */
    for (i = 0U; i < HMAC_SHA256_BLOCK_SIZE; i++) {
        pad[i] = (uint8_t)(key_block[i] ^ 0x36U);
    }
    sha256_init(&ctx);
    sha256_update(&ctx, pad, sizeof(pad));
    sha256_update(&ctx, data, data_len);
    sha256_final(&ctx, inner_hash);

    /* Outer hash: H((K' ^ opad) || inner_hash) */
    for (i = 0U; i < HMAC_SHA256_BLOCK_SIZE; i++) {
        pad[i] = (uint8_t)(key_block[i] ^ 0x5cU);
    }
    sha256_init(&ctx);
    sha256_update(&ctx, pad, sizeof(pad));
    sha256_update(&ctx, inner_hash, sizeof(inner_hash));
    sha256_final(&ctx, out);

    zero_bytes(key_block, sizeof(key_block));
    zero_bytes(pad, sizeof(pad));
    zero_bytes(inner_hash, sizeof(inner_hash));
}

int tls12_prf_sha256(const uint8_t *secret, size_t secret_len,
                     const char *label,
                     const uint8_t *seed, size_t seed_len,
                     uint8_t *out, size_t out_len) {
    uint8_t combined_seed[TLS12_PRF_SEED_MAX];
    uint8_t a_prev[SHA256_DIGEST_SIZE];
    uint8_t a_curr[SHA256_DIGEST_SIZE];
    uint8_t hmac_in[SHA256_DIGEST_SIZE + TLS12_PRF_SEED_MAX];
    uint8_t block[SHA256_DIGEST_SIZE];
    size_t label_len;
    size_t total_seed_len;
    size_t written = 0U;

    if (!out || (!secret && secret_len > 0U) || (!seed && seed_len > 0U)) {
        return -1;
    }
    if (out_len == 0U) {
        return 0;
    }

    label_len = cstr_len_local(label);
    if (label_len > TLS12_PRF_SEED_MAX || seed_len > TLS12_PRF_SEED_MAX - label_len) {
        return -1;
    }

    total_seed_len = label_len + seed_len;
    if (label_len > 0U) {
        copy_bytes(combined_seed, (const uint8_t *)label, label_len);
    }
    if (seed_len > 0U) {
        copy_bytes(combined_seed + label_len, seed, seed_len);
    }

    /* A(1) = HMAC_SHA256(secret, A(0)) where A(0) = label + seed */
    hmac_sha256(secret, secret_len, combined_seed, total_seed_len, a_prev);

    copy_bytes(hmac_in, a_prev, SHA256_DIGEST_SIZE);
    if (total_seed_len > 0U) {
        copy_bytes(hmac_in + SHA256_DIGEST_SIZE, combined_seed, total_seed_len);
    }

    while (written < out_len) {
        size_t chunk = out_len - written;
        hmac_sha256(secret, secret_len, hmac_in, SHA256_DIGEST_SIZE + total_seed_len, block);

        if (chunk > SHA256_DIGEST_SIZE) {
            chunk = SHA256_DIGEST_SIZE;
        }
        copy_bytes(out + written, block, chunk);
        written += chunk;

        if (written < out_len) {
            /* A(i) = HMAC_SHA256(secret, A(i-1)) */
            hmac_sha256(secret, secret_len, a_prev, SHA256_DIGEST_SIZE, a_curr);
            copy_bytes(a_prev, a_curr, SHA256_DIGEST_SIZE);
            copy_bytes(hmac_in, a_prev, SHA256_DIGEST_SIZE);
        }
    }

    zero_bytes(combined_seed, sizeof(combined_seed));
    zero_bytes(a_prev, sizeof(a_prev));
    zero_bytes(a_curr, sizeof(a_curr));
    zero_bytes(hmac_in, sizeof(hmac_in));
    zero_bytes(block, sizeof(block));
    return 0;
}
