#ifndef STRATA_TLS12_H
#define STRATA_TLS12_H

#include <stddef.h>
#include <stdint.h>

#define TLS12_VERSION_MAJOR    0x03U
#define TLS12_VERSION_MINOR    0x03U

#define TLS12_CT_CHANGE_CIPHER 20U
#define TLS12_CT_ALERT         21U
#define TLS12_CT_HANDSHAKE     22U
#define TLS12_CT_APP_DATA      23U

#define TLS12_HT_CLIENT_HELLO  1U
#define TLS12_HT_SERVER_HELLO  2U
#define TLS12_HT_CERTIFICATE   11U
#define TLS12_HT_SERVER_KE     12U
#define TLS12_HT_SERVER_DONE   14U
#define TLS12_HT_CLIENT_KE     16U
#define TLS12_HT_FINISHED      20U

#define TLS12_MAX_FRAG_LEN     16384U
#define TLS12_RECORD_BUF_CAP   (TLS12_MAX_FRAG_LEN + 512U)
#define TLS12_KEY_BLOCK_MAX    128U
#define TLS12_RSA_MAX_BYTES    256U

typedef struct tls_session {
    int sockfd;
    int handshake_complete;
    int saw_server_hello;
    int saw_server_done;
    int has_rsa_pubkey;
    int uses_ecdhe;
    int has_ecdhe_srv_key;
    int tx_cipher_active;
    int rx_cipher_active;
    uint64_t tx_seq;
    uint64_t rx_seq;
    uint8_t neg_major;
    uint8_t neg_minor;
    uint16_t cipher_suite;
    uint8_t session_id[32];
    uint8_t session_id_len;
    uint8_t client_random[32];
    uint8_t server_random[32];
    uint8_t premaster_secret[48];
    size_t premaster_len;
    uint8_t ecdhe_srv_x[32];
    uint8_t ecdhe_srv_y[32];
    uint8_t master_secret[48];
    uint8_t key_block[TLS12_KEY_BLOCK_MAX];
    uint8_t client_write_mac_key[32];
    uint8_t server_write_mac_key[32];
    uint8_t client_write_key[16];
    uint8_t server_write_key[16];
    uint8_t client_write_iv[16];
    uint8_t server_write_iv[16];
    uint8_t rsa_mod[TLS12_RSA_MAX_BYTES];
    size_t rsa_mod_len;
    uint8_t rsa_exp[16];
    size_t rsa_exp_len;
    uint8_t rx_rec[TLS12_RECORD_BUF_CAP];
    uint8_t tx_rec[TLS12_RECORD_BUF_CAP];
} tls_session_t;

tls_session_t *tls_session_open(int sockfd, const char *sni_host);
int tls_session_send(tls_session_t *tls, const void *buf, int len);
int tls_session_recv(tls_session_t *tls, void *buf, int len);
void tls_session_close(tls_session_t *tls);

int tls12_send_record(tls_session_t *tls, uint8_t content_type,
                      const uint8_t *payload, size_t payload_len);
int tls12_recv_record(tls_session_t *tls, uint8_t *out_type,
                      uint8_t *out_payload, size_t out_cap, size_t *out_len);
int tls12_send_client_hello(tls_session_t *tls, const char *sni_host);
int tls12_parse_server_hello(tls_session_t *tls, const uint8_t *buf, size_t len);
int tls12_parse_cert_rsa_key(tls_session_t *tls, const uint8_t *hs_msg, size_t hs_len);
int tls12_send_client_key_exchange_rsa(tls_session_t *tls);
int tls12_derive_keys_sha256(tls_session_t *tls, size_t key_block_len);

#endif
