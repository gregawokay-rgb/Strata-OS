#include <stddef.h>
#include <stdint.h>
#include "tls12.h"
#include "sha256.h"
#include "socket.h"
#include "terminal.h"

#define TLS12_MAX_SESSIONS   4
#define TLS12_MAX_RECV_LOOPS 256
#define TLS12_MAX_HS_RECORDS 16
#define BN_WORDS             64U
#define AES_BLOCK_SZ         16U
#define SHA256_DIGEST_SZ     32U

typedef struct bn2048 {
    uint32_t w[BN_WORDS];
} bn2048_t;

#define TLS12_HS_TRANSCRIPT_CAP 8192U

static void copy_u8(uint8_t *dst, const uint8_t *src, size_t len);

static tls_session_t tls_sessions[TLS12_MAX_SESSIONS];
static uint32_t prng_state = 291847561U;
static uint8_t hs_transcript[TLS12_HS_TRANSCRIPT_CAP];
static size_t hs_transcript_len = 0U;

static void hs_transcript_reset(void) {
    for (size_t i = 0U; i < TLS12_HS_TRANSCRIPT_CAP; i++) {
        hs_transcript[i] = 0U;
    }
    hs_transcript_len = 0U;
}

static int hs_transcript_append(const uint8_t *msg, size_t len) {
    if (!msg || len == 0U) return 0;
    if (hs_transcript_len + len > TLS12_HS_TRANSCRIPT_CAP) return -1;
    copy_u8(hs_transcript + hs_transcript_len, msg, len);
    hs_transcript_len += len;
    return 0;
}

/* --- AES-128 S-Box & Round Constants --- */

static const uint8_t AES_SBOX[256] = {
    99,124,119,123,242,107,111,197,48,1,103,43,254,215,171,118,
    202,130,201,125,250,89,71,240,173,212,162,175,156,164,114,192,
    183,253,147,38,54,63,247,204,52,165,229,241,113,216,49,21,
    4,199,35,195,24,150,5,154,7,18,128,226,235,39,178,117,
    9,131,44,26,27,110,90,160,82,59,214,179,41,227,47,132,
    83,209,0,237,32,252,177,91,106,203,190,57,74,76,88,207,
    208,239,170,251,67,77,51,133,69,249,2,127,80,60,159,168,
    81,163,64,143,146,157,56,245,188,182,218,33,16,255,243,210,
    205,12,19,236,95,151,68,23,196,167,126,61,100,93,25,115,
    96,129,79,220,34,42,144,136,70,238,184,20,222,94,11,219,
    224,50,58,10,73,6,36,92,194,211,172,98,145,149,228,121,
    231,200,55,109,141,213,78,169,108,86,244,234,101,122,174,8,
    186,120,37,46,28,166,180,198,232,221,116,31,75,189,139,138,
    112,62,181,102,72,3,246,14,97,53,87,185,134,193,29,158,
    225,248,152,17,105,217,142,148,155,30,135,233,206,85,40,223,
    140,161,137,13,191,230,66,104,65,153,45,15,176,84,187,22
};

static const uint8_t AES_INV_SBOX[256] = {
    82,9,106,213,48,54,165,56,191,64,163,158,129,243,215,251,
    124,227,57,130,155,47,255,135,52,142,67,68,196,222,233,203,
    84,123,148,50,166,194,35,61,238,76,149,11,66,250,195,78,
    8,46,161,102,40,217,36,178,118,91,162,73,109,139,209,37,
    114,248,246,100,134,104,152,22,212,164,92,204,93,101,182,146,
    108,112,72,80,253,237,185,218,94,21,70,87,167,141,157,132,
    144,216,171,0,140,188,211,10,247,228,88,5,184,179,69,6,
    208,44,30,143,202,63,15,2,193,175,189,3,1,19,138,107,
    58,145,17,65,79,103,220,234,151,242,207,206,240,180,230,115,
    150,172,116,34,231,173,53,133,226,249,55,232,28,117,223,110,
    71,241,26,113,29,41,197,137,111,183,98,14,170,24,190,27,
    252,86,62,75,198,210,121,32,154,219,192,254,120,205,90,244,
    31,221,168,51,136,7,199,49,177,18,16,89,39,128,236,95,
    96,81,127,169,25,181,74,13,45,229,122,159,147,201,156,239,
    160,224,59,77,174,42,245,176,200,235,187,60,131,83,153,97,
    23,43,4,126,186,119,214,38,225,105,20,99,85,33,12,125
};

static const uint8_t AES_RCON[11] = {
    0, 1, 2, 4, 8, 16, 32, 64, 128, 27, 54
};

static void zero_u8(uint8_t *dst, size_t len) {
    for (size_t i = 0U; i < len; i++) dst[i] = 0U;
}

static void copy_u8(uint8_t *dst, const uint8_t *src, size_t len) {
    for (size_t i = 0U; i < len; i++) dst[i] = src[i];
}

static int ct_eq_u8(const uint8_t *a, const uint8_t *b, size_t len) {
    uint8_t diff = 0U;
    for (size_t i = 0U; i < len; i++) diff |= (uint8_t)(a[i] ^ b[i]);
    return diff == 0U ? 1 : 0;
}

static size_t cstr_len(const char *s) {
    size_t n = 0U;
    if (!s) return 0U;
    while (s[n] != '\0') n++;
    return n;
}

static uint32_t next_u32(void) {
    uint32_t x = prng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    prng_state = x;
    return x;
}

static void fill_random(uint8_t *dst, size_t len) {
    for (size_t i = 0U; i < len; i++) dst[i] = (uint8_t)(next_u32() & 255U);
}

static void fill_nonzero_random(uint8_t *dst, size_t len) {
    for (size_t i = 0U; i < len; i++) {
        uint8_t b = 0U;
        while (b == 0U) b = (uint8_t)(next_u32() & 255U);
        dst[i] = b;
    }
}

/* --- Freestanding AES-128-CBC --- */

static uint8_t gf_mul2(uint8_t x) {
    uint8_t s = (uint8_t)(x << 1);
    if ((x & 128U) != 0U) s = (uint8_t)(s ^ 27U);
    return s;
}

static uint8_t gf_mul(uint8_t a, uint8_t b) {
    uint8_t p = 0U;
    for (int i = 0; i < 8; i++) {
        if ((b & 1U) != 0U) p = (uint8_t)(p ^ a);
        a = gf_mul2(a);
        b = (uint8_t)(b >> 1);
    }
    return p;
}

static void aes128_expand_key(const uint8_t key[16], uint8_t rk[176]) {
    copy_u8(rk, key, 16U);
    size_t bytes = 16U;
    int rcon_idx = 1;
    uint8_t temp[4];
    while (bytes < 176U) {
        for (int i = 0; i < 4; i++) temp[i] = rk[bytes - 4U + (size_t)i];
        if (bytes % 16U == 0U) {
            uint8_t t0 = temp[0];
            temp[0] = (uint8_t)(AES_SBOX[temp[1]] ^ AES_RCON[rcon_idx++]);
            temp[1] = AES_SBOX[temp[2]];
            temp[2] = AES_SBOX[temp[3]];
            temp[3] = AES_SBOX[t0];
        }
        for (int i = 0; i < 4; i++) {
            rk[bytes] = (uint8_t)(rk[bytes - 16U] ^ temp[i]);
            bytes++;
        }
    }
}

static void aes128_add_rk(uint8_t s[16], const uint8_t *rk) {
    for (int i = 0; i < 16; i++) s[i] = (uint8_t)(s[i] ^ rk[i]);
}

static void aes128_sub_bytes(uint8_t s[16]) {
    for (int i = 0; i < 16; i++) s[i] = AES_SBOX[s[i]];
}

static void aes128_inv_sub_bytes(uint8_t s[16]) {
    for (int i = 0; i < 16; i++) s[i] = AES_INV_SBOX[s[i]];
}

static void aes128_shift_rows(uint8_t s[16]) {
    uint8_t t[16];
    copy_u8(t, s, 16U);
    s[1] = t[5]; s[5] = t[9]; s[9] = t[13]; s[13] = t[1];
    s[2] = t[10]; s[6] = t[14]; s[10] = t[2]; s[14] = t[6];
    s[3] = t[15]; s[7] = t[3]; s[11] = t[7]; s[15] = t[11];
}

static void aes128_inv_shift_rows(uint8_t s[16]) {
    uint8_t t[16];
    copy_u8(t, s, 16U);
    s[1] = t[13]; s[5] = t[1]; s[9] = t[5]; s[13] = t[9];
    s[2] = t[10]; s[6] = t[14]; s[10] = t[2]; s[14] = t[6];
    s[3] = t[7]; s[7] = t[11]; s[11] = t[15]; s[15] = t[3];
}

static void aes128_mix_cols(uint8_t s[16]) {
    for (int c = 0; c < 4; c++) {
        size_t i = (size_t)c * 4U;
        uint8_t a0 = s[i], a1 = s[i + 1U], a2 = s[i + 2U], a3 = s[i + 3U];
        s[i]      = (uint8_t)(gf_mul2(a0) ^ gf_mul(a1, 3U) ^ a2 ^ a3);
        s[i + 1U] = (uint8_t)(a0 ^ gf_mul2(a1) ^ gf_mul(a2, 3U) ^ a3);
        s[i + 2U] = (uint8_t)(a0 ^ a1 ^ gf_mul2(a2) ^ gf_mul(a3, 3U));
        s[i + 3U] = (uint8_t)(gf_mul(a0, 3U) ^ a1 ^ a2 ^ gf_mul2(a3));
    }
}

static void aes128_inv_mix_cols(uint8_t s[16]) {
    for (int c = 0; c < 4; c++) {
        size_t i = (size_t)c * 4U;
        uint8_t a0 = s[i], a1 = s[i + 1U], a2 = s[i + 2U], a3 = s[i + 3U];
        s[i]      = (uint8_t)(gf_mul(a0, 14U) ^ gf_mul(a1, 11U) ^ gf_mul(a2, 13U) ^ gf_mul(a3, 9U));
        s[i + 1U] = (uint8_t)(gf_mul(a0, 9U) ^ gf_mul(a1, 14U) ^ gf_mul(a2, 11U) ^ gf_mul(a3, 13U));
        s[i + 2U] = (uint8_t)(gf_mul(a0, 13U) ^ gf_mul(a1, 9U) ^ gf_mul(a2, 14U) ^ gf_mul(a3, 11U));
        s[i + 3U] = (uint8_t)(gf_mul(a0, 11U) ^ gf_mul(a1, 13U) ^ gf_mul(a2, 9U) ^ gf_mul(a3, 14U));
    }
}

static void aes128_enc_block(const uint8_t rk[176], const uint8_t in[16], uint8_t out[16]) {
    uint8_t s[16];
    copy_u8(s, in, 16U);
    aes128_add_rk(s, rk);
    for (int r = 1; r <= 9; r++) {
        aes128_sub_bytes(s);
        aes128_shift_rows(s);
        aes128_mix_cols(s);
        aes128_add_rk(s, rk + (size_t)r * 16U);
    }
    aes128_sub_bytes(s);
    aes128_shift_rows(s);
    aes128_add_rk(s, rk + 160U);
    copy_u8(out, s, 16U);
}

static void aes128_dec_block(const uint8_t rk[176], const uint8_t in[16], uint8_t out[16]) {
    uint8_t s[16];
    copy_u8(s, in, 16U);
    aes128_add_rk(s, rk + 160U);
    for (int r = 9; r >= 1; r--) {
        aes128_inv_shift_rows(s);
        aes128_inv_sub_bytes(s);
        aes128_add_rk(s, rk + (size_t)r * 16U);
        aes128_inv_mix_cols(s);
    }
    aes128_inv_shift_rows(s);
    aes128_inv_sub_bytes(s);
    aes128_add_rk(s, rk);
    copy_u8(out, s, 16U);
}

static void aes128_cbc_encrypt(const uint8_t key[16], const uint8_t iv[16],
                             const uint8_t *plain, size_t plain_len, uint8_t *cipher) {
    uint8_t rk[176];
    uint8_t prev[16], blk[16];
    aes128_expand_key(key, rk);
    copy_u8(prev, iv, 16U);
    for (size_t off = 0U; off < plain_len; off += 16U) {
        for (int i = 0; i < 16; i++) blk[i] = (uint8_t)(plain[off + (size_t)i] ^ prev[i]);
        aes128_enc_block(rk, blk, cipher + off);
        copy_u8(prev, cipher + off, 16U);
    }
    zero_u8(rk, sizeof(rk));
}

static void aes128_cbc_decrypt(const uint8_t key[16], const uint8_t iv[16],
                             const uint8_t *cipher, size_t cipher_len, uint8_t *plain) {
    uint8_t rk[176];
    uint8_t prev[16], dec[16];
    aes128_expand_key(key, rk);
    copy_u8(prev, iv, 16U);
    for (size_t off = 0U; off < cipher_len; off += 16U) {
        aes128_dec_block(rk, cipher + off, dec);
        for (int i = 0; i < 16; i++) plain[off + (size_t)i] = (uint8_t)(dec[i] ^ prev[i]);
        copy_u8(prev, cipher + off, 16U);
    }
    zero_u8(rk, sizeof(rk));
}

/* --- Freestanding 2048-bit BigNum & RSA PKCS#1 v1.5 --- */

static void bn_zero(bn2048_t *a) {
    for (size_t i = 0U; i < BN_WORDS; i++) a->w[i] = 0U;
}

static void bn_copy(bn2048_t *dst, const bn2048_t *src) {
    for (size_t i = 0U; i < BN_WORDS; i++) dst->w[i] = src->w[i];
}

static int bn_cmp(const bn2048_t *a, const bn2048_t *b) {
    for (size_t i = BN_WORDS; i > 0U; i--) {
        size_t idx = i - 1U;
        if (a->w[idx] > b->w[idx]) return 1;
        if (a->w[idx] < b->w[idx]) return -1;
    }
    return 0;
}

static void bn_from_be(bn2048_t *a, const uint8_t *src, size_t len) {
    bn_zero(a);
    if (len > BN_WORDS * 4U) len = BN_WORDS * 4U;
    for (size_t i = 0U; i < len; i++) {
        size_t from_end = len - 1U - i;
        a->w[from_end / 4U] |= ((uint32_t)src[i]) << ((from_end % 4U) * 8U);
    }
}

static void bn_to_be(const bn2048_t *a, uint8_t *dst, size_t len) {
    for (size_t i = 0U; i < len; i++) {
        size_t from_end = len - 1U - i;
        dst[i] = (uint8_t)((a->w[from_end / 4U] >> ((from_end % 4U) * 8U)) & 255U);
    }
}

static int bn_get_bit(const bn2048_t *a, size_t bit) {
    size_t wi = bit / 32U;
    if (wi >= BN_WORDS) return 0;
    return (int)((a->w[wi] >> (bit % 32U)) & 1U);
}

static size_t bn_bit_len(const bn2048_t *a) {
    for (size_t i = BN_WORDS; i > 0U; i--) {
        uint32_t v = a->w[i - 1U];
        if (v != 0U) {
            size_t b = 32U;
            while (b > 0U && ((v >> (b - 1U)) & 1U) == 0U) b--;
            return (i - 1U) * 32U + b;
        }
    }
    return 0U;
}

static uint32_t bn_shl1(bn2048_t *a) {
    uint32_t carry = 0U;
    for (size_t i = 0U; i < BN_WORDS; i++) {
        uint32_t nc = (a->w[i] >> 31) & 1U;
        a->w[i] = (a->w[i] << 1) | carry;
        carry = nc;
    }
    return carry;
}

static void bn_sub_assign(bn2048_t *a, const bn2048_t *b) {
    uint64_t borrow = 0ULL;
    for (size_t i = 0U; i < BN_WORDS; i++) {
        uint64_t av = (uint64_t)a->w[i];
        uint64_t bv = (uint64_t)b->w[i] + borrow;
        if (av < bv) {
            a->w[i] = (uint32_t)((1ULL << 32) + av - bv);
            borrow = 1ULL;
        } else {
            a->w[i] = (uint32_t)(av - bv);
            borrow = 0ULL;
        }
    }
}

static void bn_add_mod(bn2048_t *res, const bn2048_t *a, const bn2048_t *b, const bn2048_t *m) {
    uint64_t carry = 0ULL;
    for (size_t i = 0U; i < BN_WORDS; i++) {
        uint64_t sum = (uint64_t)a->w[i] + (uint64_t)b->w[i] + carry;
        res->w[i] = (uint32_t)(sum & 4294967295ULL);
        carry = sum >> 32;
    }
    if (carry != 0ULL || bn_cmp(res, m) >= 0) bn_sub_assign(res, m);
}

static void bn_mul_mod(bn2048_t *res, const bn2048_t *a, const bn2048_t *b, const bn2048_t *m) {
    bn2048_t acc;
    bn_zero(&acc);
    size_t bits = bn_bit_len(b);
    for (size_t i = bits; i > 0U; i--) {
        uint32_t hi_carry = bn_shl1(&acc);
        if (hi_carry != 0U || bn_cmp(&acc, m) >= 0) bn_sub_assign(&acc, m);
        if (bn_get_bit(b, i - 1U)) bn_add_mod(&acc, &acc, a, m);
    }
    bn_copy(res, &acc);
}

static void bn_mod_exp(bn2048_t *out, const bn2048_t *base, const bn2048_t *exp, const bn2048_t *mod) {
    bn2048_t acc, base_red;
    bn_zero(&acc);
    acc.w[0] = 1U;
    bn_copy(&base_red, base);
    if (bn_cmp(&base_red, mod) >= 0) {
        size_t bits = bn_bit_len(&base_red);
        bn2048_t rem;
        bn_zero(&rem);
        for (size_t i = bits; i > 0U; i--) {
            bn_shl1(&rem);
            if (bn_get_bit(&base_red, i - 1U)) rem.w[0] |= 1U;
            if (bn_cmp(&rem, mod) >= 0) bn_sub_assign(&rem, mod);
        }
        bn_copy(&base_red, &rem);
    }
    size_t ebits = bn_bit_len(exp);
    for (size_t i = ebits; i > 0U; i--) {
        bn_mul_mod(&acc, &acc, &acc, mod);
        if (bn_get_bit(exp, i - 1U)) bn_mul_mod(&acc, &acc, &base_red, mod);
    }
    bn_copy(out, &acc);
}

/* --- X.509 RSA Public Key Extraction --- */

static int der_read_tlv(const uint8_t *buf, size_t len, size_t *pos,
                        uint8_t *out_tag, size_t *out_val_off, size_t *out_val_len) {
    size_t p = *pos;
    if (p + 2U > len) return -1;
    uint8_t tag = buf[p++];
    uint8_t l0 = buf[p++];
    size_t vlen = 0U;
    if ((l0 & 128U) == 0U) {
        vlen = (size_t)l0;
    } else {
        size_t n_oct = (size_t)(l0 & 127U);
        if (n_oct == 0U || n_oct > 4U || p + n_oct > len) return -1;
        for (size_t i = 0U; i < n_oct; i++) vlen = (vlen << 8) | (size_t)buf[p++];
    }
    if (p + vlen > len) return -1;
    *out_tag = tag;
    *out_val_off = p;
    *out_val_len = vlen;
    *pos = p + vlen;
    return 0;
}

static int parse_rsa_key_from_x509(tls_session_t *tls, const uint8_t *cert, size_t cert_len) {
    size_t p = 0U;
    uint8_t tag = 0U;
    size_t v_off = 0U, v_len = 0U;
    if (der_read_tlv(cert, cert_len, &p, &tag, &v_off, &v_len) < 0 || tag != 48U) return -1;
    size_t tbs_p = v_off;
    size_t tbs_end = v_off + v_len;
    if (der_read_tlv(cert, tbs_end, &tbs_p, &tag, &v_off, &v_len) < 0 || tag != 48U) return -1;

    size_t f_pos = v_off;
    size_t f_end = v_off + v_len;
    while (f_pos < f_end) {
        uint8_t itag = 0U;
        size_t iv_off = 0U, iv_len = 0U;
        if (der_read_tlv(cert, f_end, &f_pos, &itag, &iv_off, &iv_len) < 0) return -1;
        if (itag == 48U) {
            size_t sp_pos = iv_off, sp_end = iv_off + iv_len;
            uint8_t atag = 0U, btag = 0U;
            size_t aoff = 0U, alen = 0U, boff = 0U, blen = 0U;
            if (der_read_tlv(cert, sp_end, &sp_pos, &atag, &aoff, &alen) == 0 && atag == 48U &&
                sp_pos < sp_end &&
                der_read_tlv(cert, sp_end, &sp_pos, &btag, &boff, &blen) == 0 && btag == 3U && blen > 2U &&
                sp_pos == sp_end) {
                size_t kp = boff + 1U, kend = boff + blen;
                uint8_t rtag = 0U, ntag = 0U, etag = 0U;
                size_t roff = 0U, rlen = 0U, noff = 0U, nlen = 0U, eoff = 0U, elen = 0U;
                if (der_read_tlv(cert, kend, &kp, &rtag, &roff, &rlen) == 0 && rtag == 48U) {
                    size_t nep = roff, need = roff + rlen;
                    if (der_read_tlv(cert, need, &nep, &ntag, &noff, &nlen) == 0 && ntag == 2U &&
                        der_read_tlv(cert, need, &nep, &etag, &eoff, &elen) == 0 && etag == 2U) {
                        while (nlen > 0U && cert[noff] == 0U) { noff++; nlen--; }
                        while (elen > 0U && cert[eoff] == 0U) { eoff++; elen--; }
                        if (nlen == 0U || nlen > TLS12_RSA_MAX_BYTES ||
                            elen == 0U || elen > sizeof(tls->rsa_exp)) return -1;
                        copy_u8(tls->rsa_mod, cert + noff, nlen);
                        tls->rsa_mod_len = nlen;
                        copy_u8(tls->rsa_exp, cert + eoff, elen);
                        tls->rsa_exp_len = elen;
                        tls->has_rsa_pubkey = 1;
                        return 0;
                    }
                }
            }
        }
    }
    return -1;
}

int tls12_parse_cert_rsa_key(tls_session_t *tls, const uint8_t *hs_msg, size_t hs_len) {
    if (!tls || !hs_msg || hs_len < 10U || hs_msg[0] != TLS12_HT_CERTIFICATE) return -1;
    size_t body_len = ((size_t)hs_msg[1] << 16) | ((size_t)hs_msg[2] << 8) | (size_t)hs_msg[3];
    if (4U + body_len > hs_len || body_len < 6U) return -1;
    const uint8_t *p = hs_msg + 4U;
    size_t chain_len = ((size_t)p[0] << 16) | ((size_t)p[1] << 8) | (size_t)p[2];
    p += 3U;
    if (3U + chain_len > body_len || chain_len < 3U) return -1;
    size_t cert_len = ((size_t)p[0] << 16) | ((size_t)p[1] << 8) | (size_t)p[2];
    p += 3U;
    if (3U + cert_len > chain_len || cert_len == 0U) return -1;
    return parse_rsa_key_from_x509(tls, p, cert_len);
}

/* --- TCP & Record Layer (AES-128-CBC + HMAC-SHA256) --- */

static int send_all_tcp(int sockfd, const uint8_t *buf, size_t len) {
    size_t sent_total = 0U;
    while (sent_total < len) {
        size_t rem = len - sent_total;
        int req = (rem > 1024U) ? 1024 : (int)rem;
        int n = socket_send(sockfd, buf + sent_total, req, 0);
        if (n <= 0) return -1;
        sent_total += (size_t)n;
    }
    return 0;
}

static int recv_exact_tcp(int sockfd, uint8_t *buf, size_t len) {
    size_t got = 0U;
    int idle = 0;
    while (got < len) {
        int n = socket_recv(sockfd, buf + got, (int)(len - got), 0);
        if (n > 0) {
            got += (size_t)n;
            idle = 0;
        } else {
            idle++;
            if (idle >= TLS12_MAX_RECV_LOOPS) return -1;
        }
    }
    return 0;
}

static void compute_record_mac(const uint8_t mac_key[32], uint64_t seq,
                               uint8_t content_type, const uint8_t *frag,
                               size_t frag_len, uint8_t out_mac[32]) {
    uint8_t mac_in[13 + TLS12_MAX_FRAG_LEN];
    for (int i = 0; i < 8; i++) {
        mac_in[i] = (uint8_t)((seq >> ((7 - i) * 8)) & 255U);
    }
    mac_in[8] = content_type;
    mac_in[9] = TLS12_VERSION_MAJOR;
    mac_in[10] = TLS12_VERSION_MINOR;
    mac_in[11] = (uint8_t)((frag_len >> 8) & 255U);
    mac_in[12] = (uint8_t)(frag_len & 255U);
    copy_u8(mac_in + 13U, frag, frag_len);
    hmac_sha256(mac_key, 32U, mac_in, 13U + frag_len, out_mac);
}

static void log_hex8(const char *tag, const uint8_t *buf, size_t n) {
    static const char hex[] = "0123456789abcdef";
    char out[48];
    int k = 0;
    for (int i = 0; tag[i] && k < 44; i++) out[k++] = tag[i];
    for (size_t i = 0U; i < n && i < 8U && k + 2 < 46; i++) {
        out[k++] = hex[(buf[i] >> 4) & 15U];
        out[k++] = hex[buf[i] & 15U];
    }
    out[k++] = '\n';
    out[k] = '\0';
    terminal_print(out);
}

int tls12_send_record(tls_session_t *tls, uint8_t content_type,
                      const uint8_t *payload, size_t payload_len) {
    if (!tls || tls->sockfd < 0 || payload_len > TLS12_MAX_FRAG_LEN) return -1;
    if (payload_len > 0U && !payload) return -1;

    if (!tls->tx_cipher_active) {
        tls->tx_rec[0] = content_type;
        tls->tx_rec[1] = TLS12_VERSION_MAJOR;
        tls->tx_rec[2] = TLS12_VERSION_MINOR;
        tls->tx_rec[3] = (uint8_t)((payload_len >> 8) & 255U);
        tls->tx_rec[4] = (uint8_t)(payload_len & 255U);
        if (payload_len > 0U) copy_u8(tls->tx_rec + 5U, payload, payload_len);
        return send_all_tcp(tls->sockfd, tls->tx_rec, 5U + payload_len);
    }

    uint8_t mac[SHA256_DIGEST_SZ];
    compute_record_mac(tls->client_write_mac_key, tls->tx_seq, content_type,
                       payload, payload_len, mac);
    log_hex8("[TRC] wmk=", tls->client_write_mac_key, 8U);
    log_hex8("[TRC] wck=", tls->client_write_key, 8U);
    log_hex8("[TRC] mac=", mac, 8U);

    size_t data_and_mac = payload_len + SHA256_DIGEST_SZ;
    size_t pad_len = AES_BLOCK_SZ - (data_and_mac % AES_BLOCK_SZ);
    if (pad_len == 0U) pad_len = AES_BLOCK_SZ;
    size_t plain_total = data_and_mac + pad_len;
    if (AES_BLOCK_SZ + plain_total + 5U > sizeof(tls->tx_rec)) return -1;

    static uint8_t plain_buf[TLS12_MAX_FRAG_LEN + 128U];
    if (plain_total > sizeof(plain_buf)) return -1;

    if (payload_len > 0U) copy_u8(plain_buf, payload, payload_len);
    copy_u8(plain_buf + payload_len, mac, SHA256_DIGEST_SZ);
    for (size_t i = 0U; i < pad_len; i++) {
        plain_buf[data_and_mac + i] = (uint8_t)(pad_len - 1U);
    }

    uint8_t iv[AES_BLOCK_SZ];
    fill_random(iv, AES_BLOCK_SZ);

    size_t enc_len = AES_BLOCK_SZ + plain_total;
    tls->tx_rec[0] = content_type;
    tls->tx_rec[1] = TLS12_VERSION_MAJOR;
    tls->tx_rec[2] = TLS12_VERSION_MINOR;
    tls->tx_rec[3] = (uint8_t)((enc_len >> 8) & 255U);
    tls->tx_rec[4] = (uint8_t)(enc_len & 255U);
    copy_u8(tls->tx_rec + 5U, iv, AES_BLOCK_SZ);
    aes128_cbc_encrypt(tls->client_write_key, iv, plain_buf, plain_total, tls->tx_rec + 5U + AES_BLOCK_SZ);

    zero_u8(plain_buf, plain_total);
    zero_u8(mac, sizeof(mac));
    uint64_t mac_seq = tls->tx_seq;
    tls->tx_seq++;
    uint8_t dbg_mac_in[24];
    for (int i = 0; i < 8; i++) {
        dbg_mac_in[i] = (uint8_t)((mac_seq >> ((7 - i) * 8)) & 255U);
    }
    dbg_mac_in[8] = content_type;
    dbg_mac_in[9] = TLS12_VERSION_MAJOR;
    dbg_mac_in[10] = TLS12_VERSION_MINOR;
    dbg_mac_in[11] = (uint8_t)((payload_len >> 8) & 255U);
    dbg_mac_in[12] = (uint8_t)(payload_len & 255U);
    for (size_t i = 0U; i < 11U && i < payload_len; i++) {
        dbg_mac_in[13U + i] = payload[i];
    }

    log_hex8("[TRC] mi00=", dbg_mac_in, 8U);
    log_hex8("[TRC] mi08=", dbg_mac_in + 8U, 8U);
    log_hex8("[TRC] mi16=", dbg_mac_in + 16U, 8U);
    log_hex8("[TRC] wck0=", tls->client_write_key, 8U);
    log_hex8("[TRC] iv00=", iv, 8U);
    log_hex8("[TRC] iv08=", iv + 8U, 8U);
    log_hex8("[TRC] ct00=", tls->tx_rec + 5U + AES_BLOCK_SZ, 8U);
    log_hex8("[TRC] ct08=", tls->tx_rec + 5U + AES_BLOCK_SZ + 8U, 8U);
    return send_all_tcp(tls->sockfd, tls->tx_rec, 5U + enc_len);
}

int tls12_recv_record(tls_session_t *tls, uint8_t *out_type,
                      uint8_t *out_payload, size_t out_cap, size_t *out_len) {
    uint8_t hdr[5];
    size_t rec_len;
    if (!tls || tls->sockfd < 0 || !out_type || !out_payload || !out_len) return -1;
    if (recv_exact_tcp(tls->sockfd, hdr, 5U) < 0) return -1;

    rec_len = ((size_t)hdr[3] << 8) | (size_t)hdr[4];
    if (rec_len > (TLS12_MAX_FRAG_LEN + 2048U) || rec_len > sizeof(tls->rx_rec)) return -1;
    if (rec_len > 0U && recv_exact_tcp(tls->sockfd, tls->rx_rec, rec_len) < 0) return -1;

    if (!tls->rx_cipher_active) {
        if (rec_len > out_cap) return -1;
        if (rec_len > 0U) copy_u8(out_payload, tls->rx_rec, rec_len);
        *out_type = hdr[0];
        *out_len = rec_len;
        return 0;
    }

    if (rec_len < AES_BLOCK_SZ * 2U || (rec_len % AES_BLOCK_SZ) != 0U) return -1;
    const uint8_t *iv = tls->rx_rec;
    const uint8_t *ct = tls->rx_rec + AES_BLOCK_SZ;
    size_t ct_len = rec_len - AES_BLOCK_SZ;

    static uint8_t dec_buf[TLS12_MAX_FRAG_LEN + 1024U];
    if (ct_len > sizeof(dec_buf)) return -1;
    aes128_cbc_decrypt(tls->server_write_key, iv, ct, ct_len, dec_buf);

    uint8_t pad_byte = dec_buf[ct_len - 1U];
    size_t pad_len = (size_t)pad_byte + 1U;
    if (pad_len > ct_len || pad_len > 256U) return -1;
    for (size_t i = 0U; i < pad_len; i++) {
        if (dec_buf[ct_len - 1U - i] != pad_byte) return -1;
    }

    size_t plain_and_mac = ct_len - pad_len;
    if (plain_and_mac < SHA256_DIGEST_SZ) return -1;
    size_t plain_len = plain_and_mac - SHA256_DIGEST_SZ;
    if (plain_len > out_cap) return -1;

    uint8_t expected_mac[SHA256_DIGEST_SZ];
    compute_record_mac(tls->server_write_mac_key, tls->rx_seq, hdr[0],
                       dec_buf, plain_len, expected_mac);
    int ok = ct_eq_u8(dec_buf + plain_len, expected_mac, SHA256_DIGEST_SZ);
    zero_u8(expected_mac, sizeof(expected_mac));
    if (!ok) {
        zero_u8(dec_buf, ct_len);
        return -1;
    }

    if (plain_len > 0U) copy_u8(out_payload, dec_buf, plain_len);
    zero_u8(dec_buf, ct_len);
    tls->rx_seq++;
    *out_type = hdr[0];
    *out_len = plain_len;
    return 0;
}

/* --- Handshake Messages: ClientHello, ServerHello, ClientKeyExchange, Finished --- */

int tls12_send_client_hello(tls_session_t *tls, const char *sni_host) {
    uint8_t msg[300];
    size_t p = 0U;
    size_t sni_len = cstr_len(sni_host);
    int include_sni = (sni_len > 0U && sni_len <= 240U) ? 1 : 0;

    fill_random(tls->client_random, sizeof(tls->client_random));

    msg[p++] = TLS12_HT_CLIENT_HELLO;
    msg[p++] = 0U; msg[p++] = 0U; msg[p++] = 0U;
    msg[p++] = TLS12_VERSION_MAJOR;
    msg[p++] = TLS12_VERSION_MINOR;
    copy_u8(msg + p, tls->client_random, 32U);
    p += 32U;
    msg[p++] = 0U;
    /* Cipher suites: TLS_ECDHE_RSA_WITH_AES_128_CBC_SHA256 (0xC027), TLS_RSA_WITH_AES_128_CBC_SHA256 (0x003C) */
    msg[p++] = 0U; msg[p++] = 4U;
    msg[p++] = 0xC0U; msg[p++] = 0x27U;
    msg[p++] = 0x00U; msg[p++] = 0x3CU;
    msg[p++] = 1U; msg[p++] = 0U;

    size_t ext_total_pos = p;
    msg[p++] = 0U; msg[p++] = 0U;
    if (include_sni) {
        size_t name_entry_len = 1U + 2U + sni_len;
        size_t sni_list_len = 2U + name_entry_len;
        msg[p++] = 0U; msg[p++] = 0U;
        msg[p++] = (uint8_t)((sni_list_len >> 8) & 255U);
        msg[p++] = (uint8_t)(sni_list_len & 255U);
        msg[p++] = (uint8_t)((name_entry_len >> 8) & 255U);
        msg[p++] = (uint8_t)(name_entry_len & 255U);
        msg[p++] = 0U;
        msg[p++] = (uint8_t)((sni_len >> 8) & 255U);
        msg[p++] = (uint8_t)(sni_len & 255U);
        copy_u8(msg + p, (const uint8_t *)sni_host, sni_len);
        p += sni_len;
    }
    /* supported_groups (0x000A): list len 2, secp256r1 (0x0017) */
    msg[p++] = 0x00U; msg[p++] = 0x0AU;
    msg[p++] = 0x00U; msg[p++] = 0x04U;
    msg[p++] = 0x00U; msg[p++] = 0x02U;
    msg[p++] = 0x00U; msg[p++] = 0x17U;
    /* ec_point_formats (0x000B): list len 1, uncompressed (0x00) */
    msg[p++] = 0x00U; msg[p++] = 0x0BU;
    msg[p++] = 0x00U; msg[p++] = 0x02U;
    msg[p++] = 0x01U; msg[p++] = 0x00U;
    /* signature_algorithms (0x000D): list len 4 -> rsa_pkcs1_sha256 (0x0401), ecdsa_secp256r1_sha256 (0x0403) */
    msg[p++] = 0x00U; msg[p++] = 0x0DU;
    msg[p++] = 0x00U; msg[p++] = 0x06U;
    msg[p++] = 0x00U; msg[p++] = 0x04U;
    msg[p++] = 0x04U; msg[p++] = 0x01U;
    msg[p++] = 0x04U; msg[p++] = 0x03U;
    size_t all_ext_len = p - (ext_total_pos + 2U);
    msg[ext_total_pos] = (uint8_t)((all_ext_len >> 8) & 255U);
    msg[ext_total_pos + 1U] = (uint8_t)(all_ext_len & 255U);

    size_t body_len = p - 4U;
    msg[1] = (uint8_t)((body_len >> 16) & 255U);
    msg[2] = (uint8_t)((body_len >> 8) & 255U);
    msg[3] = (uint8_t)(body_len & 255U);
    if (hs_transcript_append(msg, p) < 0) return -1;
    return tls12_send_record(tls, TLS12_CT_HANDSHAKE, msg, p);
}

int tls12_parse_server_hello(tls_session_t *tls, const uint8_t *buf, size_t len) {
    if (!tls || !buf || len < 42U || buf[0] != TLS12_HT_SERVER_HELLO) return -1;
    size_t hs_len = ((size_t)buf[1] << 16) | ((size_t)buf[2] << 8) | (size_t)buf[3];
    if (4U + hs_len > len || hs_len < 38U) return -1;

    tls->neg_major = buf[4];
    tls->neg_minor = buf[5];
    if (tls->neg_major != TLS12_VERSION_MAJOR || tls->neg_minor != TLS12_VERSION_MINOR) return -1;

    copy_u8(tls->server_random, buf + 6U, 32U);
    uint8_t sid_len = buf[38];
    if (sid_len > 32U) return -1;
    size_t pos = 39U;
    if (pos + (size_t)sid_len + 3U > 4U + hs_len) return -1;

    tls->session_id_len = sid_len;
    if (sid_len > 0U) {
        copy_u8(tls->session_id, buf + pos, (size_t)sid_len);
        pos += (size_t)sid_len;
    }
    tls->cipher_suite = (uint16_t)(((uint16_t)buf[pos] << 8) | (uint16_t)buf[pos + 1U]);
    tls->uses_ecdhe = (tls->cipher_suite == 0xC027U) ? 1 : 0;
    pos += 2U;
    if (buf[pos] != 0U) return -1;
    tls->saw_server_hello = 1;
    return 0;
}


/* --- From-Scratch secp256r1 (P-256) Field & Point Arithmetic --- */

#define P256_WORDS 8U

typedef struct p256_fe {
    uint32_t w[P256_WORDS];
} p256_fe_t;

typedef struct p256_pt {
    p256_fe_t x;
    p256_fe_t y;
    int inf;
} p256_pt_t;

/* P-256 prime p = FFFFFFFF 00000001 00000000 00000000 00000000 FFFFFFFF FFFFFFFF FFFFFFFF (little-endian words) */
static const p256_fe_t P256_P = {{
    0xFFFFFFFFU, 0xFFFFFFFFU, 0xFFFFFFFFU, 0x00000000U,
    0x00000000U, 0x00000000U, 0x00000001U, 0xFFFFFFFFU
}};

/* p - 2 for Fermat inversion */
static const p256_fe_t P256_P_MINUS_2 = {{
    0xFFFFFFFDU, 0xFFFFFFFFU, 0xFFFFFFFFU, 0x00000000U,
    0x00000000U, 0x00000000U, 0x00000001U, 0xFFFFFFFFU
}};

/* b = 5AC635D8 AA3A93E7 B3EBBD55 769886BC 651D06B0 CC53B0F6 3BCE3C3E 27D2604B */
__attribute__((unused)) static const p256_fe_t P256_B = {{
    0x27D2604BU, 0x3BCE3C3EU, 0xCC53B0F6U, 0x651D06B0U,
    0x769886BCU, 0xB3EBBD55U, 0xAA3A93E7U, 0x5AC635D8U
}};

/* Generator G = (Gx, Gy) */
static const p256_fe_t P256_GX = {{
    0xD898C296U, 0xF4A13945U, 0x2DEB33A0U, 0x77037D81U,
    0x63A440F2U, 0xF8BCE6E5U, 0xE12C4247U, 0x6B17D1F2U
}};

static const p256_fe_t P256_GY = {{
    0x37BF51F5U, 0xCBB64068U, 0x6B315ECEU, 0x2BCE3357U,
    0x7C0F9E16U, 0x8EE7EB4AU, 0xFE1A7F9BU, 0x4FE342E2U
}};

static void fe_zero(p256_fe_t *a) {
    for (size_t i = 0U; i < P256_WORDS; i++) a->w[i] = 0U;
}

static void fe_one(p256_fe_t *a) {
    fe_zero(a);
    a->w[0] = 1U;
}

static void fe_copy(p256_fe_t *dst, const p256_fe_t *src) {
    for (size_t i = 0U; i < P256_WORDS; i++) dst->w[i] = src->w[i];
}

static int fe_is_zero(const p256_fe_t *a) {
    uint32_t acc = 0U;
    for (size_t i = 0U; i < P256_WORDS; i++) acc |= a->w[i];
    return acc == 0U;
}

static int fe_cmp(const p256_fe_t *a, const p256_fe_t *b) {
    for (size_t i = P256_WORDS; i > 0U; i--) {
        size_t idx = i - 1U;
        if (a->w[idx] > b->w[idx]) return 1;
        if (a->w[idx] < b->w[idx]) return -1;
    }
    return 0;
}

static void fe_from_be32(p256_fe_t *a, const uint8_t src[32]) {
    fe_zero(a);
    for (size_t i = 0U; i < 32U; i++) {
        size_t from_end = 31U - i;
        a->w[from_end / 4U] |= ((uint32_t)src[i]) << ((from_end % 4U) * 8U);
    }
}

static void fe_to_be32(const p256_fe_t *a, uint8_t dst[32]) {
    for (size_t i = 0U; i < 32U; i++) {
        size_t from_end = 31U - i;
        dst[i] = (uint8_t)((a->w[from_end / 4U] >> ((from_end % 4U) * 8U)) & 255U);
    }
}

static uint32_t fe_shl1(p256_fe_t *a) {
    uint32_t carry = 0U;
    for (size_t i = 0U; i < P256_WORDS; i++) {
        uint32_t nc = (a->w[i] >> 31) & 1U;
        a->w[i] = (a->w[i] << 1) | carry;
        carry = nc;
    }
    return carry;
}

static int fe_get_bit(const p256_fe_t *a, size_t bit) {
    if (bit >= P256_WORDS * 32U) return 0;
    return (int)((a->w[bit / 32U] >> (bit % 32U)) & 1U);
}

static void fe_sub_raw(p256_fe_t *res, const p256_fe_t *a, const p256_fe_t *b) {
    uint64_t borrow = 0ULL;
    for (size_t i = 0U; i < P256_WORDS; i++) {
        uint64_t av = (uint64_t)a->w[i];
        uint64_t bv = (uint64_t)b->w[i] + borrow;
        if (av < bv) {
            res->w[i] = (uint32_t)((1ULL << 32) + av - bv);
            borrow = 1ULL;
        } else {
            res->w[i] = (uint32_t)(av - bv);
            borrow = 0ULL;
        }
    }
}

static const p256_fe_t P256_TWO256_MOD_P;
static void fe_add_mod(p256_fe_t *res, const p256_fe_t *a, const p256_fe_t *b) {
    uint64_t carry = 0ULL;
    p256_fe_t tmp;
    for (size_t i = 0U; i < P256_WORDS; i++) {
        uint64_t sum = (uint64_t)a->w[i] + (uint64_t)b->w[i] + carry;
        tmp.w[i] = (uint32_t)(sum & 4294967295ULL);
        carry = sum >> 32;
    }
    if (carry != 0ULL) {
        fe_add_mod(&tmp, &tmp, &P256_TWO256_MOD_P);
    }
    if (fe_cmp(&tmp, &P256_P) >= 0) {
        fe_sub_raw(&tmp, &tmp, &P256_P);
    }
    fe_copy(res, &tmp);
}

static void fe_sub_mod(p256_fe_t *res, const p256_fe_t *a, const p256_fe_t *b) {
    p256_fe_t tmp;
    if (fe_cmp(a, b) >= 0) {
        fe_sub_raw(&tmp, a, b);
    } else {
        p256_fe_t diff, out;
        uint64_t borrow = 0ULL;
        fe_sub_raw(&diff, b, a);
        for (size_t i = 0U; i < P256_WORDS; i++) {
            uint64_t subtrahend = (uint64_t)diff.w[i] + borrow;
            if ((uint64_t)P256_P.w[i] < subtrahend) {
                out.w[i] = (uint32_t)((1ULL << 32) + (uint64_t)P256_P.w[i] - subtrahend);
                borrow = 1ULL;
            } else {
                out.w[i] = (uint32_t)((uint64_t)P256_P.w[i] - subtrahend);
                borrow = 0ULL;
            }
        }
        fe_copy(&tmp, &out);
    }
    fe_copy(res, &tmp);
}

/* 2^256 mod P256_P = 2^224 - 2^192 - 2^96 + 1 */
static const p256_fe_t P256_TWO256_MOD_P = {{
    0x00000001U, 0x00000000U, 0x00000000U, 0xFFFFFFFFU,
    0xFFFFFFFFU, 0xFFFFFFFFU, 0xFFFFFFFEU, 0x00000000U
}};

static void fe_mul_mod(p256_fe_t *res, const p256_fe_t *a, const p256_fe_t *b) {
    p256_fe_t acc;
    fe_zero(&acc);
    for (size_t i = 256U; i > 0U; i--) {
        uint32_t c = fe_shl1(&acc);
        if (c != 0U) {
            /* (2^256 + acc) mod p = (acc + (2^256 mod p)) mod p */
            fe_add_mod(&acc, &acc, &P256_TWO256_MOD_P);
        }
        if (fe_cmp(&acc, &P256_P) >= 0) {
            fe_sub_raw(&acc, &acc, &P256_P);
        }
        if (fe_get_bit(b, i - 1U)) {
            fe_add_mod(&acc, &acc, a);
        }
    }
    fe_copy(res, &acc);
}

static void fe_sqr_mod(p256_fe_t *res, const p256_fe_t *a) {
    fe_mul_mod(res, a, a);
}

static void fe_inv_mod(p256_fe_t *res, const p256_fe_t *a) {
    p256_fe_t acc, base;
    fe_one(&acc);
    fe_copy(&base, a);
    for (size_t i = 0U; i < 256U; i++) {
        if (fe_get_bit(&P256_P_MINUS_2, i)) {
            fe_mul_mod(&acc, &acc, &base);
        }
        fe_sqr_mod(&base, &base);
    }
    fe_copy(res, &acc);
}

static void p256_pt_double(p256_pt_t *r, const p256_pt_t *p) {
    if (p->inf || fe_is_zero(&p->y)) {
        r->inf = 1;
        fe_zero(&r->x);
        fe_zero(&r->y);
        return;
    }
    /* lambda = (3 * x^2 - 3) / (2 * y) mod p */
    p256_fe_t x2, num, two, three, two_y, inv_2y, lam, lam2, x3, rx, ry;
    fe_sqr_mod(&x2, &p->x);
    fe_zero(&three); three.w[0] = 3U;
    fe_mul_mod(&num, &x2, &three);
    fe_sub_mod(&num, &num, &three);

    fe_zero(&two); two.w[0] = 2U;
    fe_mul_mod(&two_y, &two, &p->y);
    fe_inv_mod(&inv_2y, &two_y);
    fe_mul_mod(&lam, &num, &inv_2y);

    fe_sqr_mod(&lam2, &lam);
    fe_mul_mod(&x3, &two, &p->x);
    fe_sub_mod(&rx, &lam2, &x3);

    fe_sub_mod(&ry, &p->x, &rx);
    fe_mul_mod(&ry, &lam, &ry);
    fe_sub_mod(&ry, &ry, &p->y);

    fe_copy(&r->x, &rx);
    fe_copy(&r->y, &ry);
    r->inf = 0;
}

static void p256_pt_add_affine(p256_pt_t *r, const p256_pt_t *p, const p256_fe_t *qx, const p256_fe_t *qy) {
    if (p->inf) {
        fe_copy(&r->x, qx);
        fe_copy(&r->y, qy);
        r->inf = 0;
        return;
    }
    p256_fe_t dx, dy;
    fe_sub_mod(&dx, qx, &p->x);
    fe_sub_mod(&dy, qy, &p->y);
    if (fe_is_zero(&dx)) {
        if (fe_is_zero(&dy)) {
            p256_pt_double(r, p);
        } else {
            r->inf = 1;
            fe_zero(&r->x);
            fe_zero(&r->y);
        }
        return;
    }
    p256_fe_t inv_dx, lam, lam2, rx, ry;
    fe_inv_mod(&inv_dx, &dx);
    fe_mul_mod(&lam, &dy, &inv_dx);

    fe_sqr_mod(&lam2, &lam);
    fe_sub_mod(&rx, &lam2, &p->x);
    fe_sub_mod(&rx, &rx, qx);

    fe_sub_mod(&ry, &p->x, &rx);
    fe_mul_mod(&ry, &lam, &ry);
    fe_sub_mod(&ry, &ry, &p->y);

    fe_copy(&r->x, &rx);
    fe_copy(&r->y, &ry);
    r->inf = 0;
}

static void p256_scalar_mul(p256_pt_t *out, const p256_fe_t *qx, const p256_fe_t *qy, const uint8_t scalar_be[32]) {
    p256_fe_t k_fe;
    fe_from_be32(&k_fe, scalar_be);
    p256_pt_t acc;
    acc.inf = 1;
    fe_zero(&acc.x);
    fe_zero(&acc.y);
    for (size_t i = 256U; i > 0U; i--) {
        if (!acc.inf) p256_pt_double(&acc, &acc);
        if (fe_get_bit(&k_fe, i - 1U)) {
            p256_pt_add_affine(&acc, &acc, qx, qy);
        }
    }
    fe_copy(&out->x, &acc.x);
    fe_copy(&out->y, &acc.y);
    out->inf = acc.inf;
}

static int tls12_send_client_key_exchange_ecdhe_p256(tls_session_t *tls) {
    if (!tls || !tls->has_ecdhe_srv_key) return -1;
    uint8_t priv_key[32];
    fill_random(priv_key, sizeof(priv_key));
    priv_key[0] &= 0x7FU;
    if (priv_key[31] == 0U) priv_key[31] = 1U;

    p256_pt_t cli_pub, shared;
    p256_scalar_mul(&cli_pub, &P256_GX, &P256_GY, priv_key);
    if (cli_pub.inf) {
        zero_u8(priv_key, sizeof(priv_key));
        return -1;
    }

    p256_fe_t srv_x, srv_y;
    fe_from_be32(&srv_x, tls->ecdhe_srv_x);
    fe_from_be32(&srv_y, tls->ecdhe_srv_y);
    p256_scalar_mul(&shared, &srv_x, &srv_y, priv_key);
    zero_u8(priv_key, sizeof(priv_key));
    if (shared.inf) return -1;

    fe_to_be32(&shared.x, tls->premaster_secret);
    tls->premaster_len = 32U;

    uint8_t pub_be[65];
    pub_be[0] = 0x04U;
    fe_to_be32(&cli_pub.x, pub_be + 1U);
    fe_to_be32(&cli_pub.y, pub_be + 33U);
    log_hex8("[TRC] cpub=", pub_be + 1U, 8U);
    log_hex8("[TRC] pms0=", tls->premaster_secret, 8U);

    uint8_t hs_buf[80];
    size_t cke_body_len = 1U + sizeof(pub_be);
    hs_buf[0] = TLS12_HT_CLIENT_KE;
    hs_buf[1] = (uint8_t)((cke_body_len >> 16) & 255U);
    hs_buf[2] = (uint8_t)((cke_body_len >> 8) & 255U);
    hs_buf[3] = (uint8_t)(cke_body_len & 255U);
    hs_buf[4] = (uint8_t)sizeof(pub_be);
    copy_u8(hs_buf + 5U, pub_be, sizeof(pub_be));

    if (hs_transcript_append(hs_buf, 4U + cke_body_len) < 0) {
        zero_u8(hs_buf, sizeof(hs_buf));
        return -1;
    }
    int rc = tls12_send_record(tls, TLS12_CT_HANDSHAKE, hs_buf, 4U + cke_body_len);
    zero_u8(hs_buf, sizeof(hs_buf));
    return rc;
}

int tls12_send_client_key_exchange_rsa(tls_session_t *tls) {
    if (!tls || !tls->has_rsa_pubkey || tls->rsa_mod_len < 64U) return -1;
    size_t k = tls->rsa_mod_len;
    size_t m_len = sizeof(tls->premaster_secret);
    if (k < m_len + 11U) return -1;

    uint8_t em[TLS12_RSA_MAX_BYTES];
    uint8_t enc_be[TLS12_RSA_MAX_BYTES];
    uint8_t hs_buf[TLS12_RSA_MAX_BYTES + 8U];

    tls->premaster_secret[0] = TLS12_VERSION_MAJOR;
    tls->premaster_secret[1] = TLS12_VERSION_MINOR;
    fill_random(tls->premaster_secret + 2U, m_len - 2U);
    tls->premaster_len = m_len;

    size_t ps_len = k - 3U - m_len;
    size_t idx = 0U;
    em[idx++] = 0U;
    em[idx++] = 2U;
    fill_nonzero_random(em + idx, ps_len);
    idx += ps_len;
    em[idx++] = 0U;
    copy_u8(em + idx, tls->premaster_secret, m_len);

    bn2048_t m_bn, e_bn, n_bn, c_bn;
    bn_from_be(&m_bn, em, k);
    bn_from_be(&e_bn, tls->rsa_exp, tls->rsa_exp_len);
    bn_from_be(&n_bn, tls->rsa_mod, k);
    bn_mod_exp(&c_bn, &m_bn, &e_bn, &n_bn);
    bn_to_be(&c_bn, enc_be, k);

    size_t cke_body_len = 2U + k;
    hs_buf[0] = TLS12_HT_CLIENT_KE;
    hs_buf[1] = (uint8_t)((cke_body_len >> 16) & 255U);
    hs_buf[2] = (uint8_t)((cke_body_len >> 8) & 255U);
    hs_buf[3] = (uint8_t)(cke_body_len & 255U);
    hs_buf[4] = (uint8_t)((k >> 8) & 255U);
    hs_buf[5] = (uint8_t)(k & 255U);
    copy_u8(hs_buf + 6U, enc_be, k);

    if (hs_transcript_append(hs_buf, 4U + cke_body_len) < 0) {
        zero_u8(em, sizeof(em));
        zero_u8(enc_be, sizeof(enc_be));
        zero_u8(hs_buf, sizeof(hs_buf));
        return -1;
    }
    int rc = tls12_send_record(tls, TLS12_CT_HANDSHAKE, hs_buf, 4U + cke_body_len);
    zero_u8(em, sizeof(em));
    zero_u8(enc_be, sizeof(enc_be));
    zero_u8(hs_buf, sizeof(hs_buf));
    return rc;
}

int tls12_derive_keys_sha256(tls_session_t *tls, size_t key_block_len) {
    if (!tls || key_block_len < 104U || key_block_len > TLS12_KEY_BLOCK_MAX) return -1;
    uint8_t seed[64];

    copy_u8(seed, tls->client_random, 32U);
    copy_u8(seed + 32U, tls->server_random, 32U);
    size_t pms_len = (tls->premaster_len > 0U && tls->premaster_len <= sizeof(tls->premaster_secret))
                     ? tls->premaster_len : sizeof(tls->premaster_secret);
    if (tls12_prf_sha256(tls->premaster_secret, pms_len,
                         "master secret", seed, sizeof(seed),
                         tls->master_secret, sizeof(tls->master_secret)) < 0) {
        zero_u8(seed, sizeof(seed));
        return -1;
    }

    copy_u8(seed, tls->server_random, 32U);
    copy_u8(seed + 32U, tls->client_random, 32U);
    if (tls12_prf_sha256(tls->master_secret, sizeof(tls->master_secret),
                         "key expansion", seed, sizeof(seed),
                         tls->key_block, key_block_len) < 0) {
        zero_u8(seed, sizeof(seed));
        return -1;
    }

    copy_u8(tls->client_write_mac_key, tls->key_block, 32U);
    copy_u8(tls->server_write_mac_key, tls->key_block + 32U, 32U);
    copy_u8(tls->client_write_key, tls->key_block + 64U, 16U);
    copy_u8(tls->server_write_key, tls->key_block + 80U, 16U);
    copy_u8(tls->client_write_iv, tls->key_block + 96U, 4U);
    copy_u8(tls->server_write_iv, tls->key_block + 100U, 4U);

    zero_u8(seed, sizeof(seed));
    return 0;
}

static int consume_server_flight(tls_session_t *tls) {
    for (int step = 0; step < TLS12_MAX_HS_RECORDS; step++) {
        uint8_t rec_type = 0U;
        size_t rec_len = 0U;
        if (tls12_recv_record(tls, &rec_type, tls->rx_rec, sizeof(tls->rx_rec), &rec_len) < 0) {
            terminal_print("[TLS12] recv_record failed in server flight.\n");
            return -1;
        }
        if (rec_type == TLS12_CT_ALERT) {
            char abuf[64];
            unsigned int lvl = (rec_len >= 1U) ? tls->rx_rec[0] : 0U;
            unsigned int desc = (rec_len >= 2U) ? tls->rx_rec[1] : 0U;
            int k = 0;
            const char *pfx = "[TLS12] Server Alert lvl=";
            for (int i = 0; pfx[i]; i++) abuf[k++] = pfx[i];
            abuf[k++] = (char)('0' + ((lvl / 10U) % 10U));
            abuf[k++] = (char)('0' + (lvl % 10U));
            const char *mid = " desc=";
            for (int i = 0; mid[i]; i++) abuf[k++] = mid[i];
            abuf[k++] = (char)('0' + ((desc / 100U) % 10U));
            abuf[k++] = (char)('0' + ((desc / 10U) % 10U));
            abuf[k++] = (char)('0' + (desc % 10U));
            abuf[k++] = '\n';
            abuf[k] = '\0';
            terminal_print(abuf);
            return -1;
        }
        if (rec_type != TLS12_CT_HANDSHAKE || rec_len < 4U) {
            terminal_print("[TLS12] Unexpected record type or short handshake record.\n");
            return -1;
        }

        size_t off = 0U;
        while (off + 4U <= rec_len) {
            uint8_t mtype = tls->rx_rec[off];
            size_t mlen = ((size_t)tls->rx_rec[off + 1U] << 16) |
                          ((size_t)tls->rx_rec[off + 2U] << 8) |
                          (size_t)tls->rx_rec[off + 3U];
            if (off + 4U + mlen > rec_len) {
                terminal_print("[TLS12] Truncated handshake message in record.\n");
                return -1;
            }

            if (hs_transcript_append(tls->rx_rec + off, 4U + mlen) < 0) {
                terminal_print("[TLS12] Transcript append failed.\n");
                return -1;
            }
            if (mtype == TLS12_HT_SERVER_HELLO) {
                if (tls12_parse_server_hello(tls, tls->rx_rec + off, 4U + mlen) < 0) {
                    terminal_print("[TLS12] ServerHello parse failed.\n");
                    return -1;
                }
            } else if (mtype == TLS12_HT_CERTIFICATE) {
                if (tls12_parse_cert_rsa_key(tls, tls->rx_rec + off, 4U + mlen) < 0) {
                    terminal_print("[TLS12] Certificate RSA key parse failed.\n");
                    return -1;
                }
            } else if (mtype == TLS12_HT_SERVER_KE) {
                const uint8_t *sp = tls->rx_rec + off + 4U;
                size_t slen = mlen;
                if (slen >= 70U && sp[0] == 3U && sp[1] == 0x00U && sp[2] == 0x17U && sp[3] == 65U && sp[4] == 0x04U) {
                    copy_u8(tls->ecdhe_srv_x, sp + 5U, 32U);
                    copy_u8(tls->ecdhe_srv_y, sp + 37U, 32U);
                    tls->has_ecdhe_srv_key = 1;
                } else {
                    terminal_print("[TLS12] Unsupported ServerKeyExchange curve/format.\n");
                    return -1;
                }
            } else if (mtype == TLS12_HT_SERVER_DONE) {
                tls->saw_server_done = 1;
                return 0;
            }
            off += 4U + mlen;
        }
    }
    terminal_print("[TLS12] Exceeded handshake records before ServerHelloDone.\n");
    return -1;
}

static int send_ccs_and_finished(tls_session_t *tls, const uint8_t hs_hash[32]) {
    uint8_t ccs = 1U;
    if (tls12_send_record(tls, TLS12_CT_CHANGE_CIPHER, &ccs, 1U) < 0) return -1;
    tls->tx_cipher_active = 1;
    tls->tx_seq = 0ULL;

    uint8_t verify_data[12];
    if (tls12_prf_sha256(tls->master_secret, sizeof(tls->master_secret),
                         "client finished", hs_hash, SHA256_DIGEST_SZ,
                         verify_data, sizeof(verify_data)) < 0) {
        return -1;
    }

    uint8_t fin_msg[16];
    fin_msg[0] = TLS12_HT_FINISHED;
    fin_msg[1] = 0U; fin_msg[2] = 0U; fin_msg[3] = 12U;
    copy_u8(fin_msg + 4U, verify_data, sizeof(verify_data));
    zero_u8(verify_data, sizeof(verify_data));

    if (hs_transcript_append(fin_msg, sizeof(fin_msg)) < 0) return -1;
    log_hex8("[TRC] hsd=", hs_hash, 8U);
    log_hex8("[TRC] fin=", fin_msg, 8U);
    return tls12_send_record(tls, TLS12_CT_HANDSHAKE, fin_msg, sizeof(fin_msg));
}

static int recv_server_ccs_and_finished(tls_session_t *tls, const uint8_t hs_hash[32]) {
    uint8_t rec_type = 0U;
    size_t rec_len = 0U;
    uint8_t tmp[64];

    if (tls12_recv_record(tls, &rec_type, tmp, sizeof(tmp), &rec_len) < 0) {
        terminal_print("[TLS12] Server CCS recv failed.\n");
        return -1;
    }
    if (rec_type != TLS12_CT_CHANGE_CIPHER || rec_len != 1U || tmp[0] != 1U) {
        char cbuf[96];
        unsigned int t = (unsigned int)rec_type;
        unsigned int l = (unsigned int)rec_len;
        unsigned int b0 = (rec_len >= 1U) ? (unsigned int)tmp[0] : 0U;
        unsigned int b1 = (rec_len >= 2U) ? (unsigned int)tmp[1] : 0U;
        int k = 0;
        const char *pfx = "[TLS12] Unexpected CCS t=";
        for (int i = 0; pfx[i]; i++) cbuf[k++] = pfx[i];
        cbuf[k++] = (char)('0' + ((t / 10U) % 10U));
        cbuf[k++] = (char)('0' + (t % 10U));
        const char *m1 = " len=";
        for (int i = 0; m1[i]; i++) cbuf[k++] = m1[i];
        cbuf[k++] = (char)('0' + ((l / 100U) % 10U));
        cbuf[k++] = (char)('0' + ((l / 10U) % 10U));
        cbuf[k++] = (char)('0' + (l % 10U));
        const char *m2 = " b0=";
        for (int i = 0; m2[i]; i++) cbuf[k++] = m2[i];
        cbuf[k++] = (char)('0' + ((b0 / 100U) % 10U));
        cbuf[k++] = (char)('0' + ((b0 / 10U) % 10U));
        cbuf[k++] = (char)('0' + (b0 % 10U));
        const char *m3 = " b1=";
        for (int i = 0; m3[i]; i++) cbuf[k++] = m3[i];
        cbuf[k++] = (char)('0' + ((b1 / 100U) % 10U));
        cbuf[k++] = (char)('0' + ((b1 / 10U) % 10U));
        cbuf[k++] = (char)('0' + (b1 % 10U));
        cbuf[k++] = '\n';
        cbuf[k] = '\0';
        terminal_print(cbuf);
        return -1;
    }

    tls->rx_cipher_active = 1;
    tls->rx_seq = 0ULL;

    if (tls12_recv_record(tls, &rec_type, tmp, sizeof(tmp), &rec_len) < 0) {
        terminal_print("[TLS12] Server Finished decrypt/MAC failed.\n");
        return -1;
    }
    if (rec_type != TLS12_CT_HANDSHAKE || rec_len != 16U || tmp[0] != TLS12_HT_FINISHED) {
        terminal_print("[TLS12] Unexpected Server Finished header/len.\n");
        return -1;
    }

    uint8_t expected[12];
    if (tls12_prf_sha256(tls->master_secret, sizeof(tls->master_secret),
                         "server finished", hs_hash, SHA256_DIGEST_SZ,
                         expected, sizeof(expected)) < 0) {
        terminal_print("[TLS12] Server Finished PRF failed.\n");
        return -1;
    }
    int match = ct_eq_u8(tmp + 4U, expected, sizeof(expected));
    zero_u8(expected, sizeof(expected));
    if (!match) {
        terminal_print("[TLS12] Server Finished verify_data mismatch.\n");
    }
    return match ? 0 : -1;
}

tls_session_t *tls_session_open(int sockfd, const char *sni_host) {
    tls_session_t *tls = 0;
    if (sockfd < 0) return 0;

    for (int i = 0; i < TLS12_MAX_SESSIONS; i++) {
        if (tls_sessions[i].sockfd == 0 && !tls_sessions[i].handshake_complete) {
            tls = &tls_sessions[i];
            break;
        }
    }
    if (!tls) return 0;

    zero_u8((uint8_t *)tls, sizeof(*tls));
    hs_transcript_reset();
    tls->sockfd = sockfd;

    if (tls12_send_client_hello(tls, sni_host) < 0) {
        terminal_print("[TLS12] ClientHello failed.\n");
        tls_session_close(tls);
        return 0;
    }
    if (consume_server_flight(tls) < 0 || !tls->saw_server_hello || !tls->saw_server_done) {
        terminal_print("[TLS12] Server flight failed.\n");
        tls_session_close(tls);
        return 0;
    }
    int cke_rc = tls->uses_ecdhe ? tls12_send_client_key_exchange_ecdhe_p256(tls)
                                 : tls12_send_client_key_exchange_rsa(tls);
    if (cke_rc < 0) {
        terminal_print("[TLS12] ClientKeyExchange failed.\n");
        tls_session_close(tls);
        return 0;
    }
    if (tls12_derive_keys_sha256(tls, 104U) < 0) {
        terminal_print("[TLS12] Key derivation failed.\n");
        tls_session_close(tls);
        return 0;
    }

    uint8_t hs_digest[SHA256_DIGEST_SZ];
    sha256_digest(hs_transcript, hs_transcript_len, hs_digest);

    if (send_ccs_and_finished(tls, hs_digest) < 0) {
        terminal_print("[TLS12] Client ChangeCipherSpec/Finished failed.\n");
        tls_session_close(tls);
        return 0;
    }
    sha256_digest(hs_transcript, hs_transcript_len, hs_digest);
    if (recv_server_ccs_and_finished(tls, hs_digest) < 0) {
        terminal_print("[TLS12] Server ChangeCipherSpec/Finished verification failed.\n");
        tls_session_close(tls);
        return 0;
    }

    zero_u8(hs_digest, sizeof(hs_digest));
    tls->handshake_complete = 1;
    terminal_print("[TLS12] Handshake complete (AES-128-CBC + HMAC-SHA256).\n");
    return tls;
}

int tls_session_send(tls_session_t *tls, const void *buf, int len) {
    if (!tls || !buf || len <= 0 || !tls->handshake_complete) return -1;
    if (tls12_send_record(tls, TLS12_CT_APP_DATA, (const uint8_t *)buf, (size_t)len) < 0) return -1;
    return len;
}

int tls_session_recv(tls_session_t *tls, void *buf, int len) {
    uint8_t rec_type = 0U;
    size_t rec_len = 0U;
    if (!tls || !buf || len <= 0 || !tls->handshake_complete) return -1;
    if (tls12_recv_record(tls, &rec_type, tls->rx_rec, sizeof(tls->rx_rec), &rec_len) < 0) return -1;
    if (rec_type == TLS12_CT_ALERT) {
        if (rec_len >= 2U && tls->rx_rec[1] == 0U) {
            return 0;
        }
        return -1;
    }
    if (rec_type != TLS12_CT_APP_DATA) return -1;
    size_t out_n = rec_len < (size_t)len ? rec_len : (size_t)len;
    copy_u8((uint8_t *)buf, tls->rx_rec, out_n);
    return (int)out_n;
}

void tls_session_close(tls_session_t *tls) {
    if (!tls) return;
    zero_u8((uint8_t *)tls, sizeof(*tls));
}
