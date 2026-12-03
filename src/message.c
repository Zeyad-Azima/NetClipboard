#include "ncbp/message.h"
#include "ncbp/crypto.h"
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <winsock2.h>
#else
#include <arpa/inet.h>
#endif

static void put_u16(uint8_t *p, uint16_t v) { v = htons(v); memcpy(p, &v, 2); }
static void put_u32(uint8_t *p, uint32_t v) { v = htonl(v); memcpy(p, &v, 4); }
static uint16_t get_u16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return ntohs(v); }
static uint32_t get_u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return ntohl(v); }

ncbp_msg_t *ncbp_msg_alloc(uint8_t type, const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                          uint16_t msg_id, const uint8_t *payload, size_t payload_len)
{
    ncbp_msg_t *msg = calloc(1, sizeof(*msg));
    if (!msg) return NULL;

    msg->header.magic = NCBP_MAGIC;
    msg->header.version = NCBP_VERSION;
    msg->header.type = type;
    msg->header.msg_id = msg_id;
    msg->header.timestamp = ncbp_timestamp_now();
    msg->header.payload_length = (uint32_t)payload_len;
    if (device_id)
        memcpy(msg->header.device_id, device_id, NCBP_DEVICE_ID_LEN);

    if (payload_len > 0 && payload) {
        msg->payload = malloc(payload_len);
        if (!msg->payload) { free(msg); return NULL; }
        memcpy(msg->payload, payload, payload_len);
    }
    msg->payload_len = payload_len;
    return msg;
}

void ncbp_msg_free(ncbp_msg_t *msg)
{
    if (!msg) return;
    free(msg->payload);
    free(msg);
}

int ncbp_msg_pack(const ncbp_msg_t *msg, uint8_t **out, size_t *out_len)
{
    size_t total = NCBP_HEADER_SIZE + msg->payload_len;
    uint8_t *buf = malloc(total);
    if (!buf) return -1;

    ncbp_header_t h = msg->header;
    h.payload_length = (uint32_t)msg->payload_len;
    ncbp_header_pack(&h, buf);

    if (msg->payload_len > 0 && msg->payload)
        memcpy(buf + NCBP_HEADER_SIZE, msg->payload, msg->payload_len);

    *out = buf;
    *out_len = total;
    return 0;
}

/* ---- Builders ---- */

ncbp_msg_t *ncbp_msg_hello(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                          const char *device_name,
                          const uint8_t psk[NCBP_PSK_DKLEN],
                          uint16_t msg_id)
{
    uint8_t nonce[NCBP_NONCE_LEN];
    uint8_t auth_hash[NCBP_HASH_LEN];
    ncbp_random_bytes(nonce, NCBP_NONCE_LEN);
    ncbp_compute_auth_hash(psk, nonce, auth_hash);

    size_t name_len = strlen(device_name);
    if (name_len > NCBP_MAX_DEVICE_NAME) name_len = NCBP_MAX_DEVICE_NAME;

    size_t plen = NCBP_HASH_LEN + NCBP_NONCE_LEN + 2 + name_len;
    uint8_t *payload = malloc(plen);
    if (!payload) return NULL;

    memcpy(payload, auth_hash, NCBP_HASH_LEN);
    memcpy(payload + NCBP_HASH_LEN, nonce, NCBP_NONCE_LEN);
    put_u16(payload + NCBP_HASH_LEN + NCBP_NONCE_LEN, (uint16_t)name_len);
    memcpy(payload + NCBP_HASH_LEN + NCBP_NONCE_LEN + 2, device_name, name_len);

    ncbp_msg_t *msg = ncbp_msg_alloc(NCBP_MSG_HELLO, device_id, msg_id, payload, plen);
    free(payload);
    return msg;
}

ncbp_msg_t *ncbp_msg_welcome(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                            uint32_t session_id,
                            const ncbp_peer_info_t *peers, int peer_count,
                            uint16_t msg_id)
{
    size_t plen = 4 + 2;
    for (int i = 0; i < peer_count; i++)
        plen += NCBP_DEVICE_ID_LEN + 2 + strlen(peers[i].name);

    uint8_t *payload = malloc(plen);
    if (!payload) return NULL;

    size_t off = 0;
    put_u32(payload + off, session_id); off += 4;
    put_u16(payload + off, (uint16_t)peer_count); off += 2;

    for (int i = 0; i < peer_count; i++) {
        memcpy(payload + off, peers[i].device_id, NCBP_DEVICE_ID_LEN);
        off += NCBP_DEVICE_ID_LEN;
        size_t nlen = strlen(peers[i].name);
        put_u16(payload + off, (uint16_t)nlen); off += 2;
        memcpy(payload + off, peers[i].name, nlen); off += nlen;
    }

    ncbp_msg_t *msg = ncbp_msg_alloc(NCBP_MSG_WELCOME, device_id, msg_id, payload, off);
    free(payload);
    return msg;
}

ncbp_msg_t *ncbp_msg_clip(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                         const char *text, size_t text_len,
                         uint16_t msg_id)
{
    uint8_t hash[NCBP_HASH_LEN];
    ncbp_sha256((const uint8_t *)text, text_len, hash);

    size_t plen = 1 + NCBP_HASH_LEN + 4 + text_len;
    uint8_t *payload = malloc(plen);
    if (!payload) return NULL;

    payload[0] = NCBP_CONTENT_TEXT_PLAIN;
    memcpy(payload + 1, hash, NCBP_HASH_LEN);
    put_u32(payload + 1 + NCBP_HASH_LEN, (uint32_t)text_len);
    memcpy(payload + 1 + NCBP_HASH_LEN + 4, text, text_len);

    ncbp_msg_t *msg = ncbp_msg_alloc(NCBP_MSG_CLIP, device_id, msg_id, payload, plen);
    free(payload);
    return msg;
}

ncbp_msg_t *ncbp_msg_clip_targeted(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                                  const char *text, size_t text_len,
                                  uint8_t targets[][NCBP_DEVICE_ID_LEN],
                                  int target_count, uint16_t msg_id)
{
    uint8_t hash[NCBP_HASH_LEN];
    ncbp_sha256((const uint8_t *)text, text_len, hash);

    size_t plen = 1 + NCBP_HASH_LEN + 4 + text_len + 2 + (size_t)target_count * NCBP_DEVICE_ID_LEN;
    uint8_t *payload = malloc(plen);
    if (!payload) return NULL;

    size_t off = 0;
    payload[off++] = NCBP_CONTENT_TEXT_PLAIN;
    memcpy(payload + off, hash, NCBP_HASH_LEN); off += NCBP_HASH_LEN;
    put_u32(payload + off, (uint32_t)text_len); off += 4;
    memcpy(payload + off, text, text_len); off += text_len;
    put_u16(payload + off, (uint16_t)target_count); off += 2;
    for (int i = 0; i < target_count; i++) {
        memcpy(payload + off, targets[i], NCBP_DEVICE_ID_LEN);
        off += NCBP_DEVICE_ID_LEN;
    }

    ncbp_msg_t *msg = ncbp_msg_alloc(NCBP_MSG_CLIP, device_id, msg_id, payload, off);
    free(payload);
    return msg;
}

ncbp_msg_t *ncbp_msg_clip_notify(const uint8_t source_device_id[NCBP_DEVICE_ID_LEN],
                                const char *text, size_t text_len,
                                uint16_t msg_id)
{
    ncbp_msg_t *msg = ncbp_msg_clip(source_device_id, text, text_len, msg_id);
    if (msg) msg->header.type = NCBP_MSG_CLIP_NOTIFY;
    return msg;
}

ncbp_msg_t *ncbp_msg_ping(const uint8_t device_id[NCBP_DEVICE_ID_LEN], uint16_t msg_id)
{
    uint8_t data[NCBP_PING_DATA_LEN];
    ncbp_random_bytes(data, NCBP_PING_DATA_LEN);
    return ncbp_msg_alloc(NCBP_MSG_PING, device_id, msg_id, data, NCBP_PING_DATA_LEN);
}

ncbp_msg_t *ncbp_msg_pong(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                         const uint8_t ping_data[NCBP_PING_DATA_LEN],
                         uint16_t msg_id)
{
    return ncbp_msg_alloc(NCBP_MSG_PONG, device_id, msg_id, ping_data, NCBP_PING_DATA_LEN);
}

ncbp_msg_t *ncbp_msg_peer_join(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                              const uint8_t peer_id[NCBP_DEVICE_ID_LEN],
                              const char *peer_name,
                              uint16_t msg_id)
{
    size_t nlen = strlen(peer_name);
    if (nlen > NCBP_MAX_DEVICE_NAME) nlen = NCBP_MAX_DEVICE_NAME;
    size_t plen = NCBP_DEVICE_ID_LEN + 2 + nlen;
    uint8_t *payload = malloc(plen);
    if (!payload) return NULL;

    memcpy(payload, peer_id, NCBP_DEVICE_ID_LEN);
    put_u16(payload + NCBP_DEVICE_ID_LEN, (uint16_t)nlen);
    memcpy(payload + NCBP_DEVICE_ID_LEN + 2, peer_name, nlen);

    ncbp_msg_t *msg = ncbp_msg_alloc(NCBP_MSG_PEER_JOIN, device_id, msg_id, payload, plen);
    free(payload);
    return msg;
}

ncbp_msg_t *ncbp_msg_peer_leave(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                               const uint8_t departed_id[NCBP_DEVICE_ID_LEN],
                               uint16_t msg_id)
{
    return ncbp_msg_alloc(NCBP_MSG_PEER_LEAVE, device_id, msg_id,
                         departed_id, NCBP_DEVICE_ID_LEN);
}

ncbp_msg_t *ncbp_msg_error(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                          uint16_t error_code, const char *error_msg,
                          uint16_t msg_id)
{
    size_t mlen = strlen(error_msg);
    size_t plen = 2 + 2 + mlen;
    uint8_t *payload = malloc(plen);
    if (!payload) return NULL;

    put_u16(payload, error_code);
    put_u16(payload + 2, (uint16_t)mlen);
    memcpy(payload + 4, error_msg, mlen);

    ncbp_msg_t *msg = ncbp_msg_alloc(NCBP_MSG_ERROR, device_id, msg_id, payload, plen);
    free(payload);
    return msg;
}

ncbp_msg_t *ncbp_msg_bye(const uint8_t device_id[NCBP_DEVICE_ID_LEN], uint16_t msg_id)
{
    return ncbp_msg_alloc(NCBP_MSG_BYE, device_id, msg_id, NULL, 0);
}

/* ---- Parsers ---- */

int ncbp_parse_hello(const uint8_t *payload, size_t len,
                    uint8_t auth_hash[NCBP_HASH_LEN],
                    uint8_t nonce[NCBP_NONCE_LEN],
                    char *name, size_t name_max)
{
    if (len < NCBP_HASH_LEN + NCBP_NONCE_LEN + 2) return -1;

    memcpy(auth_hash, payload, NCBP_HASH_LEN);
    memcpy(nonce, payload + NCBP_HASH_LEN, NCBP_NONCE_LEN);

    uint16_t nlen = get_u16(payload + NCBP_HASH_LEN + NCBP_NONCE_LEN);
    if ((size_t)(NCBP_HASH_LEN + NCBP_NONCE_LEN + 2 + nlen) > len) return -1;

    size_t copy = nlen < name_max - 1 ? nlen : name_max - 1;
    memcpy(name, payload + NCBP_HASH_LEN + NCBP_NONCE_LEN + 2, copy);
    name[copy] = '\0';
    return 0;
}

int ncbp_parse_welcome(const uint8_t *payload, size_t len,
                      uint32_t *session_id,
                      ncbp_peer_info_t *peers, int *peer_count, int max_peers)
{
    if (len < 6) return -1;

    *session_id = get_u32(payload);
    uint16_t count = get_u16(payload + 4);
    size_t off = 6;
    int parsed = 0;

    for (int i = 0; i < count && parsed < max_peers; i++) {
        if (off + NCBP_DEVICE_ID_LEN + 2 > len) return -1;
        memcpy(peers[parsed].device_id, payload + off, NCBP_DEVICE_ID_LEN);
        off += NCBP_DEVICE_ID_LEN;
        uint16_t nlen = get_u16(payload + off); off += 2;
        if (off + nlen > len) return -1;
        size_t copy = nlen < NCBP_MAX_DEVICE_NAME ? nlen : NCBP_MAX_DEVICE_NAME;
        memcpy(peers[parsed].name, payload + off, copy);
        peers[parsed].name[copy] = '\0';
        off += nlen;
        parsed++;
    }
    *peer_count = parsed;
    return 0;
}

int ncbp_parse_clip(const uint8_t *payload, size_t len,
                   uint8_t *content_type,
                   uint8_t content_hash[NCBP_HASH_LEN],
                   char *text, size_t *text_len, size_t text_max)
{
    if (len < 1 + NCBP_HASH_LEN + 4) return -1;

    *content_type = payload[0];
    memcpy(content_hash, payload + 1, NCBP_HASH_LEN);
    uint32_t clen = get_u32(payload + 1 + NCBP_HASH_LEN);

    if (1 + NCBP_HASH_LEN + 4 + clen > len) return -1;

    const uint8_t *content = payload + 1 + NCBP_HASH_LEN + 4;

    uint8_t actual_hash[NCBP_HASH_LEN];
    ncbp_sha256(content, clen, actual_hash);
    if (CRYPTO_memcmp(content_hash, actual_hash, NCBP_HASH_LEN) != 0)
        return -2;

    size_t copy = clen < text_max - 1 ? clen : text_max - 1;
    memcpy(text, content, copy);
    text[copy] = '\0';
    *text_len = clen;
    return 0;
}

int ncbp_parse_clip_targets(const uint8_t *payload, size_t len,
                           uint8_t (*targets)[NCBP_DEVICE_ID_LEN],
                           int *target_count, int max_targets)
{
    if (len < 1 + NCBP_HASH_LEN + 4) return -1;

    uint32_t clen = get_u32(payload + 1 + NCBP_HASH_LEN);
    size_t content_end = 1 + NCBP_HASH_LEN + 4 + clen;

    if (content_end + 2 > len) {
        *target_count = 0;
        return 0;
    }

    uint16_t count = get_u16(payload + content_end);
    if (content_end + 2 + (size_t)count * NCBP_DEVICE_ID_LEN > len) return -1;

    int parsed = count < max_targets ? count : max_targets;
    for (int i = 0; i < parsed; i++)
        memcpy(targets[i], payload + content_end + 2 + (size_t)i * NCBP_DEVICE_ID_LEN, NCBP_DEVICE_ID_LEN);

    *target_count = parsed;
    return 0;
}

int ncbp_parse_peer_join(const uint8_t *payload, size_t len,
                        uint8_t peer_id[NCBP_DEVICE_ID_LEN],
                        char *name, size_t name_max)
{
    if (len < NCBP_DEVICE_ID_LEN + 2) return -1;
    memcpy(peer_id, payload, NCBP_DEVICE_ID_LEN);
    uint16_t nlen = get_u16(payload + NCBP_DEVICE_ID_LEN);
    if ((size_t)(NCBP_DEVICE_ID_LEN + 2 + nlen) > len) return -1;
    size_t copy = nlen < name_max - 1 ? nlen : name_max - 1;
    memcpy(name, payload + NCBP_DEVICE_ID_LEN + 2, copy);
    name[copy] = '\0';
    return 0;
}

int ncbp_parse_error(const uint8_t *payload, size_t len,
                    uint16_t *code, char *msg, size_t msg_max)
{
    if (len < 4) return -1;
    *code = get_u16(payload);
    uint16_t mlen = get_u16(payload + 2);
    if ((size_t)(4 + mlen) > len) return -1;
    size_t copy = mlen < msg_max - 1 ? mlen : msg_max - 1;
    memcpy(msg, payload + 4, copy);
    msg[copy] = '\0';
    return 0;
}
