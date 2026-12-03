#include "ncbp/io.h"
#include "ncbp/log.h"
#include <stdlib.h>
#include <errno.h>

int ncbp_conn_read(ncbp_conn_t *conn, uint8_t *buf, size_t len)
{
    size_t total = 0;
    while (total < len) {
        int n;
        if (conn->ssl)
            n = SSL_read(conn->ssl, buf + total, (int)(len - total));
        else
            n = recv(conn->fd, (char *)(buf + total), (int)(len - total), 0);

        if (n <= 0) return -1;
        total += (size_t)n;
    }
    return 0;
}

int ncbp_conn_write(ncbp_conn_t *conn, const uint8_t *buf, size_t len)
{
    size_t total = 0;
    while (total < len) {
        int n;
        if (conn->ssl)
            n = SSL_write(conn->ssl, buf + total, (int)(len - total));
        else
            n = send(conn->fd, (const char *)(buf + total), (int)(len - total), 0);

        if (n <= 0) return -1;
        total += (size_t)n;
    }
    return 0;
}

ncbp_msg_t *ncbp_conn_read_msg(ncbp_conn_t *conn)
{
    uint8_t hdr_buf[NCBP_HEADER_SIZE];
    if (ncbp_conn_read(conn, hdr_buf, NCBP_HEADER_SIZE) != 0)
        return NULL;

    ncbp_header_t hdr;
    if (ncbp_header_unpack(hdr_buf, &hdr) != 0) {
        NCBP_WARN("Invalid header received");
        return NULL;
    }

    if (hdr.payload_length > NCBP_MAX_PAYLOAD) {
        NCBP_WARN("Payload too large: %u", hdr.payload_length);
        return NULL;
    }

    uint8_t *payload = NULL;
    if (hdr.payload_length > 0) {
        payload = malloc(hdr.payload_length);
        if (!payload) return NULL;
        if (ncbp_conn_read(conn, payload, hdr.payload_length) != 0) {
            free(payload);
            return NULL;
        }
    }

    ncbp_msg_t *msg = calloc(1, sizeof(*msg));
    if (!msg) { free(payload); return NULL; }
    msg->header = hdr;
    msg->payload = payload;
    msg->payload_len = hdr.payload_length;
    return msg;
}

int ncbp_conn_write_msg(ncbp_conn_t *conn, const ncbp_msg_t *msg)
{
    uint8_t *buf;
    size_t len;
    if (ncbp_msg_pack(msg, &buf, &len) != 0)
        return -1;
    int rc = ncbp_conn_write(conn, buf, len);
    free(buf);
    return rc;
}
