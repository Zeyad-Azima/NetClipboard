#ifndef NCBP_SERVER_H
#define NCBP_SERVER_H

#include <openssl/ssl.h>
#include "platform.h"
#include "protocol.h"
#include "io.h"

typedef struct {
    uint8_t         device_id[NCBP_DEVICE_ID_LEN];
    char            device_name[NCBP_MAX_DEVICE_NAME + 1];
    ncbp_conn_t      conn;
    uint32_t        session_id;
    int             authenticated;
    int             active;
    uint16_t        msg_counter;
    ncbp_thread_t   thread;
} ncbp_client_slot_t;

typedef struct {
    char            host[256];
    int             port;
    uint8_t         psk[NCBP_PSK_DKLEN];
    uint8_t         device_id[NCBP_DEVICE_ID_LEN];
    int             use_tls;
    SSL_CTX        *ssl_ctx;

    ncbp_socket_t   listen_fd;
    ncbp_client_slot_t clients[NCBP_MAX_CLIENTS];
    int             client_count;
    ncbp_mutex_t    clients_lock;
    uint32_t        session_counter;

    volatile int    running;
} ncbp_server_t;

int  ncbp_server_init(ncbp_server_t *srv, const char *host, int port,
                     const char *passphrase, int use_tls,
                     const char *cert_path, const char *key_path);
int  ncbp_server_start(ncbp_server_t *srv);
void ncbp_server_stop(ncbp_server_t *srv);
int  ncbp_server_broadcast(ncbp_server_t *srv, const ncbp_msg_t *msg,
                          const uint8_t *exclude_device_id);

#endif
