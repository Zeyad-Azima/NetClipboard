#ifndef NCBP_IO_H
#define NCBP_IO_H

#include <openssl/ssl.h>
#include "message.h"

/* Abstraction over plain socket or SSL connection */
typedef struct {
    int   fd;
    SSL  *ssl;   /* NULL for plaintext connections */
} ncbp_conn_t;

/* Read/write exact byte counts */
int ncbp_conn_read(ncbp_conn_t *conn, uint8_t *buf, size_t len);
int ncbp_conn_write(ncbp_conn_t *conn, const uint8_t *buf, size_t len);

/* Read one framed NCBP message. Caller frees with ncbp_msg_free(). */
ncbp_msg_t *ncbp_conn_read_msg(ncbp_conn_t *conn);

/* Write one framed NCBP message. */
int ncbp_conn_write_msg(ncbp_conn_t *conn, const ncbp_msg_t *msg);

#endif
