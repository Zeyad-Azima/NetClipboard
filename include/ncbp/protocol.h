#ifndef NCBP_PROTOCOL_H
#define NCBP_PROTOCOL_H

#include <stdint.h>
#include <stddef.h>

#define NCBP_MAGIC           0x4E42
#define NCBP_VERSION         0x01
#define NCBP_HEADER_SIZE     36
#define NCBP_MAX_PAYLOAD     1048576
#define NCBP_MAX_DEVICE_NAME 255
#define NCBP_DEFAULT_PORT    31337
#define NCBP_PING_INTERVAL   30
#define NCBP_PONG_TIMEOUT    10
#define NCBP_HELLO_TIMEOUT   5
#define NCBP_BYE_TIMEOUT     5
#define NCBP_MAX_CLIENTS     50
#define NCBP_PSK_ITERATIONS  100000
#define NCBP_PSK_DKLEN       32
#define NCBP_DEVICE_ID_LEN   16
#define NCBP_HASH_LEN        32
#define NCBP_NONCE_LEN       16
#define NCBP_PING_DATA_LEN   8

#define NCBP_PSK_SALT        "NCBP-v1-salt"
#define NCBP_PSK_SALT_LEN    12

enum ncbp_msg_type {
    NCBP_MSG_HELLO       = 0x01,
    NCBP_MSG_WELCOME     = 0x02,
    NCBP_MSG_CLIP        = 0x03,
    NCBP_MSG_CLIP_NOTIFY = 0x04,
    NCBP_MSG_PING        = 0x05,
    NCBP_MSG_PONG        = 0x06,
    NCBP_MSG_PEER_JOIN   = 0x07,
    NCBP_MSG_PEER_LEAVE  = 0x08,
    NCBP_MSG_ERROR       = 0x09,
    NCBP_MSG_BYE         = 0x0A,
};

enum ncbp_error_code {
    NCBP_ERR_AUTH_FAILED       = 0x0001,
    NCBP_ERR_VERSION_MISMATCH  = 0x0002,
    NCBP_ERR_PAYLOAD_TOO_LARGE = 0x0003,
    NCBP_ERR_INVALID_MESSAGE   = 0x0004,
    NCBP_ERR_SERVER_FULL       = 0x0005,
    NCBP_ERR_INTERNAL_ERROR    = 0x0006,
};

enum ncbp_content_type {
    NCBP_CONTENT_TEXT_PLAIN = 0x01,
};

enum ncbp_flag {
    NCBP_FLAG_ACK_REQ = 0x0001,
    NCBP_FLAG_ACK_RSP = 0x0002,
    NCBP_FLAG_ENCRYPT = 0x0004,
};

typedef struct {
    uint16_t magic;
    uint8_t  version;
    uint8_t  type;
    uint16_t flags;
    uint16_t msg_id;
    uint32_t payload_length;
    uint64_t timestamp;
    uint8_t  device_id[NCBP_DEVICE_ID_LEN];
} ncbp_header_t;

int  ncbp_header_pack(const ncbp_header_t *h, uint8_t buf[NCBP_HEADER_SIZE]);
int  ncbp_header_unpack(const uint8_t buf[NCBP_HEADER_SIZE], ncbp_header_t *h);
uint64_t ncbp_timestamp_now(void);
void ncbp_generate_device_id(uint8_t out[NCBP_DEVICE_ID_LEN]);

#endif
