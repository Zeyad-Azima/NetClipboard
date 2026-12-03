#ifndef NCBP_CLIENT_H
#define NCBP_CLIENT_H

#include <openssl/ssl.h>
#include "platform.h"
#include "protocol.h"
#include "message.h"
#include "io.h"

typedef enum {
    NCBP_MODE_BOTH = 0,
    NCBP_MODE_SEND = 1,
    NCBP_MODE_RECV = 2,
} ncbp_client_mode_t;

typedef void (*ncbp_clip_callback_t)(const char *text, size_t len,
                                    const uint8_t source_id[NCBP_DEVICE_ID_LEN],
                                    void *user_data);
typedef void (*ncbp_peer_callback_t)(const uint8_t peer_id[NCBP_DEVICE_ID_LEN],
                                    const char *name, int joined,
                                    void *user_data);

typedef struct {
    char            server_host[256];
    int             server_port;
    uint8_t         psk[NCBP_PSK_DKLEN];
    uint8_t         device_id[NCBP_DEVICE_ID_LEN];
    char            device_name[NCBP_MAX_DEVICE_NAME + 1];
    int             use_tls;
    int             interactive;
    ncbp_client_mode_t mode;

    char            send_to[NCBP_MAX_CLIENTS][NCBP_MAX_DEVICE_NAME + 1];
    int             send_to_count;
    char            recv_from[NCBP_MAX_CLIENTS][NCBP_MAX_DEVICE_NAME + 1];
    int             recv_from_count;

    ncbp_conn_t      conn;
    SSL_CTX        *ssl_ctx;
    uint32_t        session_id;
    uint16_t        msg_counter;

    volatile int    running;
    ncbp_thread_t   recv_thread;
    ncbp_thread_t   clip_thread;

    uint8_t         last_clip_hash[NCBP_HASH_LEN];
    volatile int    setting_clipboard;

    ncbp_clip_callback_t on_clip;
    ncbp_peer_callback_t on_peer;
    void               *callback_data;

    ncbp_peer_info_t peers[NCBP_MAX_CLIENTS];
    int             peer_count;
    ncbp_mutex_t    peers_lock;
} ncbp_client_t;

int  ncbp_client_init(ncbp_client_t *cli, const char *server_host, int server_port,
                     const char *passphrase, const char *device_name, int use_tls);
int  ncbp_client_connect(ncbp_client_t *cli);
int  ncbp_client_send_clip(ncbp_client_t *cli, const char *text, size_t len);
void ncbp_client_disconnect(ncbp_client_t *cli);
int  ncbp_client_run(ncbp_client_t *cli);

#endif
