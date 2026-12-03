#include "ncbp-Bridging-Header.h"
#include <string.h>
#include <pthread.h>

static void ios_clip_callback(const char *text, size_t len,
                               const uint8_t source_id[NCBP_DEVICE_ID_LEN],
                               void *user_data)
{
    ncbp_ios_client_t *c = user_data;
    if (!c->clip_cb) return;

    char source_name[NCBP_MAX_DEVICE_NAME + 1] = "unknown";
    pthread_mutex_lock(&c->client.peers_lock);
    for (int i = 0; i < c->client.peer_count; i++) {
        if (memcmp(c->client.peers[i].device_id, source_id, NCBP_DEVICE_ID_LEN) == 0) {
            strncpy(source_name, c->client.peers[i].name, NCBP_MAX_DEVICE_NAME);
            break;
        }
    }
    pthread_mutex_unlock(&c->client.peers_lock);

    c->clip_cb(text, len, source_name, c->cb_ctx);
}

static void ios_peer_callback(const uint8_t peer_id[NCBP_DEVICE_ID_LEN],
                               const char *name, int joined, void *user_data)
{
    ncbp_ios_client_t *c = user_data;
    (void)peer_id;
    if (c->peer_cb)
        c->peer_cb(name, joined, c->cb_ctx);
}

int ncbp_ios_init(ncbp_ios_client_t *c, const char *host, int port,
                 const char *passphrase, const char *device_name, int use_tls)
{
    memset(c, 0, sizeof(*c));
    int rc = ncbp_client_init(&c->client, host, port, passphrase, device_name, use_tls);
    if (rc != 0) return rc;
    c->client.interactive = 0;
    c->client.on_clip = ios_clip_callback;
    c->client.on_peer = ios_peer_callback;
    c->client.callback_data = c;
    return 0;
}

static void *connect_thread(void *arg)
{
    ncbp_ios_client_t *c = arg;
    if (ncbp_client_connect(&c->client) == 0)
        ncbp_client_run(&c->client);
    return NULL;
}

int ncbp_ios_connect(ncbp_ios_client_t *c)
{
    pthread_t t;
    return pthread_create(&t, NULL, connect_thread, c);
}

void ncbp_ios_disconnect(ncbp_ios_client_t *c)
{
    ncbp_client_disconnect(&c->client);
}

int ncbp_ios_send_clip(ncbp_ios_client_t *c, const char *text, size_t len)
{
    return ncbp_client_send_clip(&c->client, text, len);
}

int ncbp_ios_peer_count(ncbp_ios_client_t *c)
{
    pthread_mutex_lock(&c->client.peers_lock);
    int count = c->client.peer_count;
    pthread_mutex_unlock(&c->client.peers_lock);
    return count;
}

int ncbp_ios_peer_name(ncbp_ios_client_t *c, int index, char *buf, size_t buf_len)
{
    pthread_mutex_lock(&c->client.peers_lock);
    if (index < 0 || index >= c->client.peer_count) {
        pthread_mutex_unlock(&c->client.peers_lock);
        return -1;
    }
    strncpy(buf, c->client.peers[index].name, buf_len - 1);
    buf[buf_len - 1] = '\0';
    pthread_mutex_unlock(&c->client.peers_lock);
    return 0;
}

void ncbp_ios_set_mode(ncbp_ios_client_t *c, int mode)
{
    c->client.mode = (ncbp_client_mode_t)mode;
}

int ncbp_ios_is_connected(ncbp_ios_client_t *c)
{
    return c->client.running && c->client.conn.fd >= 0;
}
