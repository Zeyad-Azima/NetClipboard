#ifndef NCBP_CRYPTO_H
#define NCBP_CRYPTO_H

#include <stdint.h>
#include <openssl/ssl.h>
#include "protocol.h"

/* PSK derivation: PBKDF2-HMAC-SHA256 */
int ncbp_derive_psk(const char *passphrase, uint8_t out[NCBP_PSK_DKLEN]);

/* Auth hash: HMAC-SHA256(psk, nonce) */
int ncbp_compute_auth_hash(const uint8_t psk[NCBP_PSK_DKLEN],
                          const uint8_t nonce[NCBP_NONCE_LEN],
                          uint8_t out[NCBP_HASH_LEN]);

int ncbp_verify_auth_hash(const uint8_t psk[NCBP_PSK_DKLEN],
                         const uint8_t nonce[NCBP_NONCE_LEN],
                         const uint8_t auth_hash[NCBP_HASH_LEN]);

/* SHA-256 of arbitrary data */
int ncbp_sha256(const uint8_t *data, size_t len, uint8_t out[NCBP_HASH_LEN]);

/* TLS context creation */
SSL_CTX *ncbp_tls_server_ctx(const char *cert_path, const char *key_path);
SSL_CTX *ncbp_tls_client_ctx(void);

/* Self-signed certificate generation */
int ncbp_generate_self_signed_cert(const char *cert_path, const char *key_path);

/* Random bytes */
int ncbp_random_bytes(uint8_t *buf, size_t len);

#endif
