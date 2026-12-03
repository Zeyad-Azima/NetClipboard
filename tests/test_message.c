#include "ncbp/message.h"
#include "ncbp/crypto.h"

TEST(test_hello_roundtrip)
{
    uint8_t dev_id[NCBP_DEVICE_ID_LEN];
    ncbp_generate_device_id(dev_id);
    uint8_t psk[NCBP_PSK_DKLEN];
    ncbp_derive_psk("test-pass", psk);

    ncbp_msg_t *msg = ncbp_msg_hello(dev_id, "TestDevice", psk, 1);
    ASSERT(msg != NULL);
    ASSERT_EQ(msg->header.type, NCBP_MSG_HELLO);
    ASSERT_MEM_EQ(msg->header.device_id, dev_id, NCBP_DEVICE_ID_LEN);

    uint8_t auth_hash[NCBP_HASH_LEN], nonce[NCBP_NONCE_LEN];
    char name[256];
    ASSERT_EQ(ncbp_parse_hello(msg->payload, msg->payload_len,
                              auth_hash, nonce, name, sizeof(name)), 0);
    ASSERT_STR_EQ(name, "TestDevice");
    ASSERT_EQ(ncbp_verify_auth_hash(psk, nonce, auth_hash), 0);

    ncbp_msg_free(msg);
    return 0;
}

TEST(test_welcome_roundtrip)
{
    uint8_t dev_id[NCBP_DEVICE_ID_LEN];
    ncbp_generate_device_id(dev_id);

    ncbp_peer_info_t peers[2];
    ncbp_generate_device_id(peers[0].device_id);
    strcpy(peers[0].name, "Laptop");
    ncbp_generate_device_id(peers[1].device_id);
    strcpy(peers[1].name, "Phone");

    ncbp_msg_t *msg = ncbp_msg_welcome(dev_id, 42, peers, 2, 1);
    ASSERT(msg != NULL);
    ASSERT_EQ(msg->header.type, NCBP_MSG_WELCOME);

    uint32_t session_id;
    ncbp_peer_info_t parsed_peers[10];
    int peer_count;
    ASSERT_EQ(ncbp_parse_welcome(msg->payload, msg->payload_len,
                                &session_id, parsed_peers, &peer_count, 10), 0);
    ASSERT_EQ(session_id, 42);
    ASSERT_EQ(peer_count, 2);
    ASSERT_STR_EQ(parsed_peers[0].name, "Laptop");
    ASSERT_STR_EQ(parsed_peers[1].name, "Phone");
    ASSERT_MEM_EQ(parsed_peers[0].device_id, peers[0].device_id, NCBP_DEVICE_ID_LEN);

    ncbp_msg_free(msg);
    return 0;
}

TEST(test_clip_roundtrip)
{
    uint8_t dev_id[NCBP_DEVICE_ID_LEN];
    ncbp_generate_device_id(dev_id);
    const char *text = "Hello, clipboard!";
    size_t text_len = strlen(text);

    ncbp_msg_t *msg = ncbp_msg_clip(dev_id, text, text_len, 5);
    ASSERT(msg != NULL);
    ASSERT_EQ(msg->header.type, NCBP_MSG_CLIP);

    uint8_t ct;
    uint8_t hash[NCBP_HASH_LEN];
    char parsed_text[1024];
    size_t parsed_len;
    ASSERT_EQ(ncbp_parse_clip(msg->payload, msg->payload_len,
                             &ct, hash, parsed_text, &parsed_len, sizeof(parsed_text)), 0);
    ASSERT_EQ(ct, NCBP_CONTENT_TEXT_PLAIN);
    ASSERT_EQ(parsed_len, text_len);
    ASSERT_STR_EQ(parsed_text, text);

    ncbp_msg_free(msg);
    return 0;
}

TEST(test_clip_hash_integrity)
{
    uint8_t dev_id[NCBP_DEVICE_ID_LEN];
    ncbp_generate_device_id(dev_id);

    ncbp_msg_t *msg = ncbp_msg_clip(dev_id, "good data", 9, 1);
    ASSERT(msg != NULL);

    /* Corrupt the hash */
    msg->payload[1] ^= 0xFF;

    uint8_t ct;
    uint8_t hash[NCBP_HASH_LEN];
    char text[1024];
    size_t len;
    /* Should fail with -2 (hash mismatch) */
    ASSERT_EQ(ncbp_parse_clip(msg->payload, msg->payload_len,
                             &ct, hash, text, &len, sizeof(text)), -2);

    ncbp_msg_free(msg);
    return 0;
}

TEST(test_clip_unicode)
{
    uint8_t dev_id[NCBP_DEVICE_ID_LEN];
    ncbp_generate_device_id(dev_id);
    /* UTF-8 encoded: snowman + clipboard emoji + chinese */
    const char *text = "\xe2\x98\x83 \xf0\x9f\x93\x8b \xe4\xbd\xa0\xe5\xa5\xbd";
    size_t text_len = strlen(text);

    ncbp_msg_t *msg = ncbp_msg_clip(dev_id, text, text_len, 1);
    ASSERT(msg != NULL);

    uint8_t ct;
    uint8_t hash[NCBP_HASH_LEN];
    char parsed[1024];
    size_t parsed_len;
    ASSERT_EQ(ncbp_parse_clip(msg->payload, msg->payload_len,
                             &ct, hash, parsed, &parsed_len, sizeof(parsed)), 0);
    ASSERT_EQ(parsed_len, text_len);
    ASSERT_MEM_EQ(parsed, text, text_len);

    ncbp_msg_free(msg);
    return 0;
}

TEST(test_ping_pong)
{
    uint8_t dev_id[NCBP_DEVICE_ID_LEN];
    ncbp_generate_device_id(dev_id);

    ncbp_msg_t *ping = ncbp_msg_ping(dev_id, 10);
    ASSERT(ping != NULL);
    ASSERT_EQ(ping->header.type, NCBP_MSG_PING);
    ASSERT_EQ(ping->payload_len, NCBP_PING_DATA_LEN);

    ncbp_msg_t *pong = ncbp_msg_pong(dev_id, ping->payload, 11);
    ASSERT(pong != NULL);
    ASSERT_EQ(pong->header.type, NCBP_MSG_PONG);
    ASSERT_MEM_EQ(pong->payload, ping->payload, NCBP_PING_DATA_LEN);

    ncbp_msg_free(ping);
    ncbp_msg_free(pong);
    return 0;
}

TEST(test_peer_join_roundtrip)
{
    uint8_t server_id[NCBP_DEVICE_ID_LEN], peer_id[NCBP_DEVICE_ID_LEN];
    ncbp_generate_device_id(server_id);
    ncbp_generate_device_id(peer_id);

    ncbp_msg_t *msg = ncbp_msg_peer_join(server_id, peer_id, "NewPeer", 1);
    ASSERT(msg != NULL);
    ASSERT_EQ(msg->header.type, NCBP_MSG_PEER_JOIN);

    uint8_t parsed_id[NCBP_DEVICE_ID_LEN];
    char name[256];
    ASSERT_EQ(ncbp_parse_peer_join(msg->payload, msg->payload_len,
                                  parsed_id, name, sizeof(name)), 0);
    ASSERT_MEM_EQ(parsed_id, peer_id, NCBP_DEVICE_ID_LEN);
    ASSERT_STR_EQ(name, "NewPeer");

    ncbp_msg_free(msg);
    return 0;
}

TEST(test_error_roundtrip)
{
    uint8_t dev_id[NCBP_DEVICE_ID_LEN];
    ncbp_generate_device_id(dev_id);

    ncbp_msg_t *msg = ncbp_msg_error(dev_id, NCBP_ERR_AUTH_FAILED, "Bad key", 1);
    ASSERT(msg != NULL);

    uint16_t code;
    char errmsg[256];
    ASSERT_EQ(ncbp_parse_error(msg->payload, msg->payload_len,
                              &code, errmsg, sizeof(errmsg)), 0);
    ASSERT_EQ(code, NCBP_ERR_AUTH_FAILED);
    ASSERT_STR_EQ(errmsg, "Bad key");

    ncbp_msg_free(msg);
    return 0;
}

TEST(test_bye)
{
    uint8_t dev_id[NCBP_DEVICE_ID_LEN];
    ncbp_generate_device_id(dev_id);

    ncbp_msg_t *msg = ncbp_msg_bye(dev_id, 99);
    ASSERT(msg != NULL);
    ASSERT_EQ(msg->header.type, NCBP_MSG_BYE);
    ASSERT_EQ(msg->payload_len, 0);

    ncbp_msg_free(msg);
    return 0;
}
