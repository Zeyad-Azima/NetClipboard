#include "ncbp/crypto.h"
#include "ncbp/log.h"
#include <string.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>
#include <openssl/x509.h>
#include <openssl/pem.h>
#include <openssl/err.h>
#ifdef _WIN32
#include <io.h>
#include <direct.h>
#else
#include <sys/stat.h>
#endif

int ncbp_derive_psk(const char *passphrase, uint8_t out[NCBP_PSK_DKLEN])
{
    return PKCS5_PBKDF2_HMAC(
        passphrase, (int)strlen(passphrase),
        (const unsigned char *)NCBP_PSK_SALT, NCBP_PSK_SALT_LEN,
        NCBP_PSK_ITERATIONS, EVP_sha256(),
        NCBP_PSK_DKLEN, out
    ) == 1 ? 0 : -1;
}

int ncbp_compute_auth_hash(const uint8_t psk[NCBP_PSK_DKLEN],
                          const uint8_t nonce[NCBP_NONCE_LEN],
                          uint8_t out[NCBP_HASH_LEN])
{
    unsigned int len = NCBP_HASH_LEN;
    if (!HMAC(EVP_sha256(), psk, NCBP_PSK_DKLEN, nonce, NCBP_NONCE_LEN, out, &len))
        return -1;
    return 0;
}

int ncbp_verify_auth_hash(const uint8_t psk[NCBP_PSK_DKLEN],
                         const uint8_t nonce[NCBP_NONCE_LEN],
                         const uint8_t auth_hash[NCBP_HASH_LEN])
{
    uint8_t expected[NCBP_HASH_LEN];
    if (ncbp_compute_auth_hash(psk, nonce, expected) != 0)
        return -1;
    return CRYPTO_memcmp(expected, auth_hash, NCBP_HASH_LEN) == 0 ? 0 : -1;
}

int ncbp_sha256(const uint8_t *data, size_t len, uint8_t out[NCBP_HASH_LEN])
{
    unsigned int md_len = NCBP_HASH_LEN;
    if (!EVP_Digest(data, len, out, &md_len, EVP_sha256(), NULL))
        return -1;
    return 0;
}

int ncbp_random_bytes(uint8_t *buf, size_t len)
{
    return RAND_bytes(buf, (int)len) == 1 ? 0 : -1;
}

SSL_CTX *ncbp_tls_server_ctx(const char *cert_path, const char *key_path)
{
    SSL_CTX *ctx = SSL_CTX_new(TLS_server_method());
    if (!ctx) return NULL;

    SSL_CTX_set_min_proto_version(ctx, TLS1_3_VERSION);

    if (SSL_CTX_use_certificate_file(ctx, cert_path, SSL_FILETYPE_PEM) != 1) {
        NCBP_ERROR("Failed to load certificate: %s", cert_path);
        SSL_CTX_free(ctx);
        return NULL;
    }
    if (SSL_CTX_use_PrivateKey_file(ctx, key_path, SSL_FILETYPE_PEM) != 1) {
        NCBP_ERROR("Failed to load private key: %s", key_path);
        SSL_CTX_free(ctx);
        return NULL;
    }
    return ctx;
}

SSL_CTX *ncbp_tls_client_ctx(void)
{
    SSL_CTX *ctx = SSL_CTX_new(TLS_client_method());
    if (!ctx) return NULL;

    SSL_CTX_set_min_proto_version(ctx, TLS1_3_VERSION);
    /* LAN self-signed: skip verification */
    SSL_CTX_set_verify(ctx, SSL_VERIFY_NONE, NULL);
    return ctx;
}

int ncbp_generate_self_signed_cert(const char *cert_path, const char *key_path)
{
    int ret = -1;
    EVP_PKEY *pkey = NULL;
    EVP_PKEY_CTX *pctx = NULL;
    X509 *x509 = NULL;
    X509_NAME *name = NULL;
    FILE *f = NULL;

    pctx = EVP_PKEY_CTX_new_id(EVP_PKEY_RSA, NULL);
    if (!pctx) goto cleanup;
    if (EVP_PKEY_keygen_init(pctx) <= 0) goto cleanup;
    if (EVP_PKEY_CTX_set_rsa_keygen_bits(pctx, 2048) <= 0) goto cleanup;
    if (EVP_PKEY_keygen(pctx, &pkey) <= 0) goto cleanup;

    x509 = X509_new();
    if (!x509) goto cleanup;

    ASN1_INTEGER_set(X509_get_serialNumber(x509), 1);
    X509_gmtime_adj(X509_getm_notBefore(x509), 0);
    X509_gmtime_adj(X509_getm_notAfter(x509), 365 * 10 * 24 * 3600L);
    X509_set_pubkey(x509, pkey);

    name = X509_get_subject_name(x509);
    X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC,
                               (unsigned char *)"NCBP Server", -1, -1, 0);
    X509_NAME_add_entry_by_txt(name, "O", MBSTRING_ASC,
                               (unsigned char *)"NetClipboard", -1, -1, 0);
    X509_set_issuer_name(x509, name);

    if (X509_sign(x509, pkey, EVP_sha256()) == 0) goto cleanup;

    f = fopen(key_path, "w");
    if (!f) goto cleanup;
    PEM_write_PrivateKey(f, pkey, NULL, NULL, 0, NULL, NULL);
    fclose(f);
#ifndef _WIN32
    chmod(key_path, 0600);
#endif

    f = fopen(cert_path, "w");
    if (!f) goto cleanup;
    PEM_write_X509(f, x509);
    fclose(f);
    f = NULL;

    ret = 0;
    NCBP_INFO("Generated self-signed certificate");

cleanup:
    if (f) fclose(f);
    X509_free(x509);
    EVP_PKEY_free(pkey);
    EVP_PKEY_CTX_free(pctx);
    if (ret != 0)
        NCBP_ERROR("Certificate generation failed: %s",
                  ERR_error_string(ERR_get_error(), NULL));
    return ret;
}
