#include "ncbp/protocol.h"
#include "ncbp/crypto.h"

TEST(test_header_pack_unpack)
{
    uint8_t dev_id[NCBP_DEVICE_ID_LEN];
    ncbp_generate_device_id(dev_id);

    ncbp_header_t h = {
        .magic = NCBP_MAGIC,
        .version = NCBP_VERSION,
        .type = NCBP_MSG_CLIP,
        .flags = 0,
        .msg_id = 42,
        .payload_length = 1234,
        .timestamp = ncbp_timestamp_now(),
    };
    memcpy(h.device_id, dev_id, NCBP_DEVICE_ID_LEN);

    uint8_t buf[NCBP_HEADER_SIZE];
    ASSERT_EQ(ncbp_header_pack(&h, buf), 0);

    ncbp_header_t h2;
    ASSERT_EQ(ncbp_header_unpack(buf, &h2), 0);
    ASSERT_EQ(h2.magic, NCBP_MAGIC);
    ASSERT_EQ(h2.version, NCBP_VERSION);
    ASSERT_EQ(h2.type, NCBP_MSG_CLIP);
    ASSERT_EQ(h2.msg_id, 42);
    ASSERT_EQ(h2.payload_length, 1234);
    ASSERT_MEM_EQ(h2.device_id, dev_id, NCBP_DEVICE_ID_LEN);
    return 0;
}

TEST(test_header_invalid_magic)
{
    uint8_t buf[NCBP_HEADER_SIZE] = {0};
    ncbp_header_t h;
    ASSERT_NE(ncbp_header_unpack(buf, &h), 0);
    return 0;
}

TEST(test_timestamp)
{
    uint64_t t1 = ncbp_timestamp_now();
    ASSERT(t1 > 1000000000000ULL); /* after 2001 */
    uint64_t t2 = ncbp_timestamp_now();
    ASSERT(t2 >= t1);
    return 0;
}

TEST(test_device_id_generation)
{
    uint8_t id1[NCBP_DEVICE_ID_LEN], id2[NCBP_DEVICE_ID_LEN];
    ncbp_generate_device_id(id1);
    ncbp_generate_device_id(id2);
    /* Two random UUIDs should not be equal */
    ASSERT(memcmp(id1, id2, NCBP_DEVICE_ID_LEN) != 0);
    /* Check UUID v4 variant bits */
    ASSERT_EQ((id1[6] & 0xF0), 0x40);
    ASSERT_EQ((id1[8] & 0xC0), 0x80);
    return 0;
}

TEST(test_psk_derivation)
{
    uint8_t psk[NCBP_PSK_DKLEN];
    ASSERT_EQ(ncbp_derive_psk("test-pass", psk), 0);
    /* Should be 32 bytes of non-zero (statistically) */
    int nonzero = 0;
    for (int i = 0; i < NCBP_PSK_DKLEN; i++)
        if (psk[i] != 0) nonzero++;
    ASSERT(nonzero > 0);
    return 0;
}

TEST(test_psk_deterministic)
{
    uint8_t psk1[NCBP_PSK_DKLEN], psk2[NCBP_PSK_DKLEN];
    ncbp_derive_psk("same-pass", psk1);
    ncbp_derive_psk("same-pass", psk2);
    ASSERT_MEM_EQ(psk1, psk2, NCBP_PSK_DKLEN);

    uint8_t psk3[NCBP_PSK_DKLEN];
    ncbp_derive_psk("different-pass", psk3);
    ASSERT(memcmp(psk1, psk3, NCBP_PSK_DKLEN) != 0);
    return 0;
}

TEST(test_auth_hash_verify)
{
    uint8_t psk[NCBP_PSK_DKLEN];
    ncbp_derive_psk("secret", psk);

    uint8_t nonce[NCBP_NONCE_LEN] = {1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    uint8_t hash[NCBP_HASH_LEN];
    ASSERT_EQ(ncbp_compute_auth_hash(psk, nonce, hash), 0);
    ASSERT_EQ(ncbp_verify_auth_hash(psk, nonce, hash), 0);
    return 0;
}

TEST(test_auth_hash_wrong_psk)
{
    uint8_t psk_good[NCBP_PSK_DKLEN], psk_bad[NCBP_PSK_DKLEN];
    ncbp_derive_psk("correct", psk_good);
    ncbp_derive_psk("wrong", psk_bad);

    uint8_t nonce[NCBP_NONCE_LEN];
    ncbp_random_bytes(nonce, NCBP_NONCE_LEN);
    uint8_t hash[NCBP_HASH_LEN];
    ncbp_compute_auth_hash(psk_good, nonce, hash);
    ASSERT_NE(ncbp_verify_auth_hash(psk_bad, nonce, hash), 0);
    return 0;
}

TEST(test_sha256)
{
    uint8_t hash[NCBP_HASH_LEN];
    const char *data = "hello";
    ASSERT_EQ(ncbp_sha256((const uint8_t *)data, 5, hash), 0);
    /* Known SHA-256 of "hello": 2cf24dba... */
    ASSERT_EQ(hash[0], 0x2c);
    ASSERT_EQ(hash[1], 0xf2);
    return 0;
}
