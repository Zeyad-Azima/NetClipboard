#ifndef NCBP_MESSAGE_H
#define NCBP_MESSAGE_H

#include "protocol.h"

typedef struct {
    ncbp_header_t header;
    uint8_t     *payload;
    size_t       payload_len;
} ncbp_msg_t;

ncbp_msg_t *ncbp_msg_alloc(uint8_t type, const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                          uint16_t msg_id, const uint8_t *payload, size_t payload_len);
void        ncbp_msg_free(ncbp_msg_t *msg);
int         ncbp_msg_pack(const ncbp_msg_t *msg, uint8_t **out, size_t *out_len);

/* Builders — all return heap-allocated ncbp_msg_t*, caller frees with ncbp_msg_free() */

ncbp_msg_t *ncbp_msg_hello(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                          const char *device_name,
                          const uint8_t psk[NCBP_PSK_DKLEN],
                          uint16_t msg_id);

typedef struct {
    uint8_t device_id[NCBP_DEVICE_ID_LEN];
    char    name[NCBP_MAX_DEVICE_NAME + 1];
} ncbp_peer_info_t;

ncbp_msg_t *ncbp_msg_welcome(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                            uint32_t session_id,
                            const ncbp_peer_info_t *peers, int peer_count,
                            uint16_t msg_id);

ncbp_msg_t *ncbp_msg_clip(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                         const char *text, size_t text_len,
                         uint16_t msg_id);

ncbp_msg_t *ncbp_msg_clip_targeted(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                                  const char *text, size_t text_len,
                                  uint8_t targets[][NCBP_DEVICE_ID_LEN],
                                  int target_count, uint16_t msg_id);

ncbp_msg_t *ncbp_msg_clip_notify(const uint8_t source_device_id[NCBP_DEVICE_ID_LEN],
                                const char *text, size_t text_len,
                                uint16_t msg_id);

ncbp_msg_t *ncbp_msg_ping(const uint8_t device_id[NCBP_DEVICE_ID_LEN], uint16_t msg_id);

ncbp_msg_t *ncbp_msg_pong(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                         const uint8_t ping_data[NCBP_PING_DATA_LEN],
                         uint16_t msg_id);

ncbp_msg_t *ncbp_msg_peer_join(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                              const uint8_t peer_id[NCBP_DEVICE_ID_LEN],
                              const char *peer_name,
                              uint16_t msg_id);

ncbp_msg_t *ncbp_msg_peer_leave(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                               const uint8_t departed_id[NCBP_DEVICE_ID_LEN],
                               uint16_t msg_id);

ncbp_msg_t *ncbp_msg_error(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                          uint16_t error_code, const char *error_msg,
                          uint16_t msg_id);

ncbp_msg_t *ncbp_msg_bye(const uint8_t device_id[NCBP_DEVICE_ID_LEN], uint16_t msg_id);

/* Parsers */

int ncbp_parse_hello(const uint8_t *payload, size_t len,
                    uint8_t auth_hash[NCBP_HASH_LEN],
                    uint8_t nonce[NCBP_NONCE_LEN],
                    char *name, size_t name_max);

int ncbp_parse_welcome(const uint8_t *payload, size_t len,
                      uint32_t *session_id,
                      ncbp_peer_info_t *peers, int *peer_count, int max_peers);

int ncbp_parse_clip(const uint8_t *payload, size_t len,
                   uint8_t *content_type,
                   uint8_t content_hash[NCBP_HASH_LEN],
                   char *text, size_t *text_len, size_t text_max);

int ncbp_parse_clip_targets(const uint8_t *payload, size_t len,
                           uint8_t (*targets)[NCBP_DEVICE_ID_LEN],
                           int *target_count, int max_targets);

int ncbp_parse_peer_join(const uint8_t *payload, size_t len,
                        uint8_t peer_id[NCBP_DEVICE_ID_LEN],
                        char *name, size_t name_max);

int ncbp_parse_error(const uint8_t *payload, size_t len,
                    uint16_t *code, char *msg, size_t msg_max);

#endif
