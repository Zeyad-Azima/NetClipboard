#include "ncbp/server.h"
#include "ncbp/message.h"
#include "ncbp/crypto.h"
#include "ncbp/log.h"

#include <stdlib.h>
#include <string.h>
#include <errno.h>

static int find_free_slot(ncbp_server_t *srv)
{
    for (int i = 0; i < NCBP_MAX_CLIENTS; i++) {
        if (!srv->clients[i].active)
            return i;
    }
    return -1;
}


int ncbp_server_broadcast(ncbp_server_t *srv, const ncbp_msg_t *msg,
                         const uint8_t *exclude_device_id)
{
    uint8_t *buf;
    size_t len;
    if (ncbp_msg_pack(msg, &buf, &len) != 0)
        return -1;

    ncbp_mutex_lock(&srv->clients_lock);
    for (int i = 0; i < NCBP_MAX_CLIENTS; i++) {
        ncbp_client_slot_t *c = &srv->clients[i];
        if (!c->active || !c->authenticated)
            continue;
        if (exclude_device_id &&
            memcmp(c->device_id, exclude_device_id, NCBP_DEVICE_ID_LEN) == 0)
            continue;
        ncbp_conn_write(&c->conn, buf, len);
    }
    ncbp_mutex_unlock(&srv->clients_lock);
    free(buf);
    return 0;
}

static int broadcast_targeted(ncbp_server_t *srv, const ncbp_msg_t *msg,
                              const uint8_t *exclude_device_id,
                              uint8_t targets[][NCBP_DEVICE_ID_LEN],
                              int target_count)
{
    uint8_t *buf;
    size_t len;
    if (ncbp_msg_pack(msg, &buf, &len) != 0)
        return -1;

    ncbp_mutex_lock(&srv->clients_lock);
    for (int i = 0; i < NCBP_MAX_CLIENTS; i++) {
        ncbp_client_slot_t *c = &srv->clients[i];
        if (!c->active || !c->authenticated)
            continue;
        if (exclude_device_id &&
            memcmp(c->device_id, exclude_device_id, NCBP_DEVICE_ID_LEN) == 0)
            continue;

        int matched = 0;
        for (int t = 0; t < target_count; t++) {
            if (memcmp(c->device_id, targets[t], NCBP_DEVICE_ID_LEN) == 0) {
                matched = 1;
                break;
            }
        }
        if (!matched) continue;
        ncbp_conn_write(&c->conn, buf, len);
    }
    ncbp_mutex_unlock(&srv->clients_lock);
    free(buf);
    return 0;
}

static int authenticate_client(ncbp_server_t *srv, ncbp_client_slot_t *slot)
{
    ncbp_msg_t *msg = ncbp_conn_read_msg(&slot->conn);
    if (!msg) {
        NCBP_WARN("Failed to read HELLO from client");
        return -1;
    }

    if (msg->header.type != NCBP_MSG_HELLO) {
        NCBP_WARN("Expected HELLO, got 0x%02X", msg->header.type);
        ncbp_msg_t *err = ncbp_msg_error(srv->device_id, NCBP_ERR_INVALID_MESSAGE,
                                        "Expected HELLO", 0);
        if (err) { ncbp_conn_write_msg(&slot->conn, err); ncbp_msg_free(err); }
        ncbp_msg_free(msg);
        return -1;
    }

    uint8_t auth_hash[NCBP_HASH_LEN], nonce[NCBP_NONCE_LEN];
    char name[NCBP_MAX_DEVICE_NAME + 1];

    if (ncbp_parse_hello(msg->payload, msg->payload_len, auth_hash, nonce, name, sizeof(name)) != 0) {
        ncbp_msg_free(msg);
        return -1;
    }

    memcpy(slot->device_id, msg->header.device_id, NCBP_DEVICE_ID_LEN);
    ncbp_msg_free(msg);

    if (ncbp_verify_auth_hash(srv->psk, nonce, auth_hash) != 0) {
        NCBP_WARN("AUTH_FAILED from %s", name);
        ncbp_msg_t *err = ncbp_msg_error(srv->device_id, NCBP_ERR_AUTH_FAILED,
                                        "Invalid passphrase", 0);
        if (err) { ncbp_conn_write_msg(&slot->conn, err); ncbp_msg_free(err); }
        return -1;
    }

    strncpy(slot->device_name, name, NCBP_MAX_DEVICE_NAME);
    slot->device_name[NCBP_MAX_DEVICE_NAME] = '\0';
    slot->session_id = ++srv->session_counter;
    slot->authenticated = 1;

    /* Build peer list for WELCOME */
    ncbp_peer_info_t peers[NCBP_MAX_CLIENTS];
    int peer_count = 0;

    ncbp_mutex_lock(&srv->clients_lock);
    for (int i = 0; i < NCBP_MAX_CLIENTS; i++) {
        ncbp_client_slot_t *c = &srv->clients[i];
        if (c->active && c->authenticated &&
            memcmp(c->device_id, slot->device_id, NCBP_DEVICE_ID_LEN) != 0) {
            memcpy(peers[peer_count].device_id, c->device_id, NCBP_DEVICE_ID_LEN);
            strncpy(peers[peer_count].name, c->device_name, NCBP_MAX_DEVICE_NAME);
            peers[peer_count].name[NCBP_MAX_DEVICE_NAME] = '\0';
            peer_count++;
        }
    }
    ncbp_mutex_unlock(&srv->clients_lock);

    ncbp_msg_t *welcome = ncbp_msg_welcome(srv->device_id, slot->session_id,
                                          peers, peer_count, 0);
    if (!welcome) return -1;
    int rc = ncbp_conn_write_msg(&slot->conn, welcome);
    ncbp_msg_free(welcome);
    if (rc != 0) return -1;

    NCBP_INFO("Authenticated: %s (session=%u)", name, slot->session_id);

    /* Broadcast PEER_JOIN */
    ncbp_msg_t *join = ncbp_msg_peer_join(srv->device_id, slot->device_id, slot->device_name, 0);
    if (join) {
        ncbp_server_broadcast(srv, join, slot->device_id);
        ncbp_msg_free(join);
    }

    return 0;
}

static void handle_clip(ncbp_server_t *srv, ncbp_client_slot_t *slot, ncbp_msg_t *msg)
{
    uint8_t ct;
    uint8_t hash[NCBP_HASH_LEN];
    char *text = malloc(NCBP_MAX_PAYLOAD);
    if (!text) return;
    size_t text_len;

    if (ncbp_parse_clip(msg->payload, msg->payload_len, &ct, hash,
                       text, &text_len, NCBP_MAX_PAYLOAD) != 0) {
        NCBP_WARN("Invalid CLIP from %s", slot->device_name);
        free(text);
        return;
    }

    uint8_t targets[NCBP_MAX_CLIENTS][NCBP_DEVICE_ID_LEN];
    int target_count = 0;
    ncbp_parse_clip_targets(msg->payload, msg->payload_len,
                           targets, &target_count, NCBP_MAX_CLIENTS);

    ncbp_msg_t *notify = ncbp_msg_clip_notify(slot->device_id, text, text_len, 0);
    free(text);
    if (!notify) return;

    if (target_count > 0) {
        NCBP_INFO("CLIP from %s: %zu chars → %d target(s)",
                 slot->device_name, text_len, target_count);
        broadcast_targeted(srv, notify, slot->device_id, targets, target_count);
    } else {
        NCBP_INFO("CLIP from %s: %zu chars → all", slot->device_name, text_len);
        ncbp_server_broadcast(srv, notify, slot->device_id);
    }
    ncbp_msg_free(notify);
}

static void client_loop(ncbp_server_t *srv, ncbp_client_slot_t *slot)
{
    while (srv->running && slot->active) {
        ncbp_msg_t *msg = ncbp_conn_read_msg(&slot->conn);
        if (!msg) {
            NCBP_INFO("Client %s disconnected", slot->device_name);
            break;
        }

        switch (msg->header.type) {
        case NCBP_MSG_CLIP:
            handle_clip(srv, slot, msg);
            break;
        case NCBP_MSG_PING: {
            ncbp_msg_t *pong = ncbp_msg_pong(srv->device_id,
                                            msg->payload, slot->msg_counter++);
            if (pong) {
                ncbp_conn_write_msg(&slot->conn, pong);
                ncbp_msg_free(pong);
            }
            break;
        }
        case NCBP_MSG_PONG:
            break;
        case NCBP_MSG_BYE:
            NCBP_INFO("BYE from %s", slot->device_name);
            ncbp_msg_free(msg);
            return;
        default:
            NCBP_WARN("Unexpected type 0x%02X from %s", msg->header.type, slot->device_name);
        }

        ncbp_msg_free(msg);
    }
}

static void remove_client(ncbp_server_t *srv, ncbp_client_slot_t *slot)
{
    uint8_t dev_id[NCBP_DEVICE_ID_LEN];
    memcpy(dev_id, slot->device_id, NCBP_DEVICE_ID_LEN);
    int was_auth = slot->authenticated;

    if (slot->conn.ssl) {
        SSL_shutdown(slot->conn.ssl);
        SSL_free(slot->conn.ssl);
        slot->conn.ssl = NULL;
    }
    if (slot->conn.fd != NCBP_INVALID_SOCKET) {
        ncbp_closesocket(slot->conn.fd);
        slot->conn.fd = NCBP_INVALID_SOCKET;
    }

    ncbp_mutex_lock(&srv->clients_lock);
    slot->active = 0;
    slot->authenticated = 0;
    srv->client_count--;
    ncbp_mutex_unlock(&srv->clients_lock);

    if (was_auth) {
        NCBP_INFO("Removed client %s", slot->device_name);
        ncbp_msg_t *leave = ncbp_msg_peer_leave(srv->device_id, dev_id, 0);
        if (leave) {
            ncbp_server_broadcast(srv, leave, NULL);
            ncbp_msg_free(leave);
        }
    }
}

static void *client_thread(void *arg)
{
    struct { ncbp_server_t *srv; int slot_idx; } *ctx = arg;
    ncbp_server_t *srv = ctx->srv;
    ncbp_client_slot_t *slot = &srv->clients[ctx->slot_idx];
    free(ctx);

    /* TLS handshake */
    if (srv->use_tls) {
        slot->conn.ssl = SSL_new(srv->ssl_ctx);
        SSL_set_fd(slot->conn.ssl, (int)slot->conn.fd);
        if (SSL_accept(slot->conn.ssl) <= 0) {
            NCBP_WARN("TLS handshake failed");
            remove_client(srv, slot);
            return NULL;
        }
    }

    if (authenticate_client(srv, slot) == 0)
        client_loop(srv, slot);

    remove_client(srv, slot);
    return NULL;
}

int ncbp_server_init(ncbp_server_t *srv, const char *host, int port,
                    const char *passphrase, int use_tls,
                    const char *cert_path, const char *key_path)
{
    memset(srv, 0, sizeof(*srv));
    strncpy(srv->host, host, sizeof(srv->host) - 1);
    srv->port = port;
    srv->use_tls = use_tls;
    srv->listen_fd = NCBP_INVALID_SOCKET;
    srv->running = 0;

    ncbp_generate_device_id(srv->device_id);
    if (ncbp_derive_psk(passphrase, srv->psk) != 0)
        return -1;

    ncbp_mutex_init(&srv->clients_lock);

    for (int i = 0; i < NCBP_MAX_CLIENTS; i++) {
        srv->clients[i].conn.fd = NCBP_INVALID_SOCKET;
        srv->clients[i].active = 0;
    }

    if (use_tls) {
        if (cert_path && key_path) {
            if (ncbp_access(cert_path, 0) != 0 || ncbp_access(key_path, 0) != 0) {
                if (ncbp_generate_self_signed_cert(cert_path, key_path) != 0)
                    return -1;
            }
            srv->ssl_ctx = ncbp_tls_server_ctx(cert_path, key_path);
        } else {
            const char *dc = "certs/ncbp-server.crt";
            const char *dk = "certs/ncbp-server.key";
            if (ncbp_access(dc, 0) != 0 || ncbp_access(dk, 0) != 0) {
                ncbp_mkdir("certs");
                if (ncbp_generate_self_signed_cert(dc, dk) != 0)
                    return -1;
            }
            srv->ssl_ctx = ncbp_tls_server_ctx(dc, dk);
        }
        if (!srv->ssl_ctx) return -1;
    }

    return 0;
}

int ncbp_server_start(ncbp_server_t *srv)
{
    srv->listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (srv->listen_fd == NCBP_INVALID_SOCKET) {
        NCBP_ERROR("socket(): %s", strerror(errno));
        return -1;
    }

    int opt = 1;
    setsockopt(srv->listen_fd, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(srv->port);
    inet_pton(AF_INET, srv->host, &addr.sin_addr);

    if (bind(srv->listen_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        NCBP_ERROR("bind(): %s", strerror(errno));
        ncbp_closesocket(srv->listen_fd);
        return -1;
    }

    if (listen(srv->listen_fd, 32) < 0) {
        NCBP_ERROR("listen(): %s", strerror(errno));
        ncbp_closesocket(srv->listen_fd);
        return -1;
    }

    srv->running = 1;
    NCBP_INFO("NCBP Server listening on %s:%d%s",
             srv->host, srv->port, srv->use_tls ? " (TLS)" : "");

    while (srv->running) {
        struct sockaddr_in client_addr;
        int addrlen = sizeof(client_addr);
        ncbp_socket_t fd = accept(srv->listen_fd, (struct sockaddr *)&client_addr,
#ifdef _WIN32
                                  &addrlen);
#else
                                  (socklen_t *)&addrlen);
#endif
        if (fd == NCBP_INVALID_SOCKET) {
#ifndef _WIN32
            if (errno == EINTR) continue;
#endif
            if (!srv->running) break;
            NCBP_ERROR("accept() failed");
            continue;
        }

        int nodelay = 1;
        setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, (const char *)&nodelay, sizeof(nodelay));

        char client_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, sizeof(client_ip));
        NCBP_INFO("New connection from %s:%d", client_ip, ntohs(client_addr.sin_port));

        ncbp_mutex_lock(&srv->clients_lock);
        int idx = find_free_slot(srv);
        if (idx < 0) {
            ncbp_mutex_unlock(&srv->clients_lock);
            NCBP_WARN("Server full, rejecting connection");
            ncbp_closesocket(fd);
            continue;
        }

        ncbp_client_slot_t *slot = &srv->clients[idx];
        memset(slot, 0, sizeof(*slot));
        slot->conn.fd = fd;
        slot->conn.ssl = NULL;
        slot->active = 1;
        srv->client_count++;
        ncbp_mutex_unlock(&srv->clients_lock);

        struct { ncbp_server_t *srv; int slot_idx; } *ctx = malloc(sizeof(*ctx));
        ctx->srv = srv;
        ctx->slot_idx = idx;

        ncbp_thread_create(&slot->thread, client_thread, ctx);
        ncbp_thread_detach(slot->thread);
    }

    return 0;
}

void ncbp_server_stop(ncbp_server_t *srv)
{
    srv->running = 0;

    if (srv->listen_fd != NCBP_INVALID_SOCKET) {
        shutdown(srv->listen_fd, SHUT_RDWR);
        ncbp_closesocket(srv->listen_fd);
        srv->listen_fd = NCBP_INVALID_SOCKET;
    }

    ncbp_mutex_lock(&srv->clients_lock);
    for (int i = 0; i < NCBP_MAX_CLIENTS; i++) {
        if (srv->clients[i].active) {
            if (srv->clients[i].conn.ssl) {
                SSL_shutdown(srv->clients[i].conn.ssl);
                SSL_free(srv->clients[i].conn.ssl);
                srv->clients[i].conn.ssl = NULL;
            }
            if (srv->clients[i].conn.fd != NCBP_INVALID_SOCKET) {
                shutdown(srv->clients[i].conn.fd, SHUT_RDWR);
                ncbp_closesocket(srv->clients[i].conn.fd);
                srv->clients[i].conn.fd = NCBP_INVALID_SOCKET;
            }
            srv->clients[i].active = 0;
        }
    }
    srv->client_count = 0;
    ncbp_mutex_unlock(&srv->clients_lock);

    if (srv->ssl_ctx) {
        SSL_CTX_free(srv->ssl_ctx);
        srv->ssl_ctx = NULL;
    }

    ncbp_mutex_destroy(&srv->clients_lock);
    NCBP_INFO("Server stopped");
}
