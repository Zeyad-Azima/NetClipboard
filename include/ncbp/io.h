#ifndef NCBP_IO_H
#define NCBP_IO_H

#include <openssl/ssl.h>
#include "platform.h"
#include "message.h"

typedef struct {
    ncbp_socket_t fd;
    SSL          *ssl;
} ncbp_conn_t;

int ncbp_conn_read(ncbp_conn_t *conn, uint8_t *buf, size_t len);
int ncbp_conn_write(ncbp_conn_t *conn, const uint8_t *buf, size_t len);
ncbp_msg_t *ncbp_conn_read_msg(ncbp_conn_t *conn);
int ncbp_conn_write_msg(ncbp_conn_t *conn, const ncbp_msg_t *msg);

#endif
