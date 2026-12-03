#include "ncbp/client.h"
#include "ncbp/crypto.h"
#include "ncbp/clipboard.h"
#include "ncbp/log.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <errno.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/tcp.h>
#include <netdb.h>

int ncbp_client_init(ncbp_client_t *cli, const char *server_host, int server_port,
                    const char *passphrase, const char *device_name, int use_tls)
{
    memset(cli, 0, sizeof(*cli));
    strncpy(cli->server_host, server_host, sizeof(cli->server_host) - 1);
    cli->server_port = server_port;
    cli->use_tls = use_tls;
    cli->conn.fd = -1;
    cli->running = 0;

    ncbp_generate_device_id(cli->device_id);

    if (device_name)
        strncpy(cli->device_name, device_name, NCBP_MAX_DEVICE_NAME);
    else
        gethostname(cli->device_name, NCBP_MAX_DEVICE_NAME);
    cli->device_name[NCBP_MAX_DEVICE_NAME] = '\0';

    if (ncbp_derive_psk(passphrase, cli->psk) != 0)
        return -1;

    pthread_mutex_init(&cli->peers_lock, NULL);

    if (use_tls) {
        cli->ssl_ctx = ncbp_tls_client_ctx();
        if (!cli->ssl_ctx) return -1;
    }

    return 0;
}

int ncbp_client_connect(ncbp_client_t *cli)
{
    struct addrinfo hints = { .ai_family = AF_INET, .ai_socktype = SOCK_STREAM };
    struct addrinfo *res;
    char port_str[16];
    snprintf(port_str, sizeof(port_str), "%d", cli->server_port);

    if (getaddrinfo(cli->server_host, port_str, &hints, &res) != 0) {
        NCBP_ERROR("Cannot resolve %s", cli->server_host);
        return -1;
    }

    cli->conn.fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (cli->conn.fd < 0) {
        freeaddrinfo(res);
        return -1;
    }

    int nodelay = 1;
    setsockopt(cli->conn.fd, IPPROTO_TCP, TCP_NODELAY, &nodelay, sizeof(nodelay));

    if (connect(cli->conn.fd, res->ai_addr, res->ai_addrlen) < 0) {
        NCBP_ERROR("connect(): %s", strerror(errno));
        close(cli->conn.fd);
        cli->conn.fd = -1;
        freeaddrinfo(res);
        return -1;
    }
    freeaddrinfo(res);

    NCBP_INFO("Connected to %s:%d", cli->server_host, cli->server_port);

    /* TLS handshake */
    if (cli->use_tls) {
        cli->conn.ssl = SSL_new(cli->ssl_ctx);
        SSL_set_fd(cli->conn.ssl, cli->conn.fd);
        if (SSL_connect(cli->conn.ssl) <= 0) {
            NCBP_ERROR("TLS handshake failed");
            return -1;
        }
        NCBP_INFO("TLS established: %s / %s",
                 SSL_get_version(cli->conn.ssl),
                 SSL_get_cipher(cli->conn.ssl));
    }

    /* Send HELLO */
    ncbp_msg_t *hello = ncbp_msg_hello(cli->device_id, cli->device_name,
                                      cli->psk, cli->msg_counter++);
    if (!hello) return -1;
    if (ncbp_conn_write_msg(&cli->conn, hello) != 0) {
        ncbp_msg_free(hello);
        return -1;
    }
    ncbp_msg_free(hello);

    /* Read WELCOME or ERROR */
    ncbp_msg_t *resp = ncbp_conn_read_msg(&cli->conn);
    if (!resp) return -1;

    if (resp->header.type == NCBP_MSG_ERROR) {
        uint16_t code;
        char errmsg[512];
        ncbp_parse_error(resp->payload, resp->payload_len, &code, errmsg, sizeof(errmsg));
        NCBP_ERROR("Server rejected: [%u] %s", code, errmsg);
        ncbp_msg_free(resp);
        return -1;
    }

    if (resp->header.type != NCBP_MSG_WELCOME) {
        NCBP_ERROR("Expected WELCOME, got 0x%02X", resp->header.type);
        ncbp_msg_free(resp);
        return -1;
    }

    ncbp_peer_info_t peers[NCBP_MAX_CLIENTS];
    int peer_count = 0;
    ncbp_parse_welcome(resp->payload, resp->payload_len,
                      &cli->session_id, peers, &peer_count, NCBP_MAX_CLIENTS);
    ncbp_msg_free(resp);

    pthread_mutex_lock(&cli->peers_lock);
    cli->peer_count = peer_count;
    memcpy(cli->peers, peers, peer_count * sizeof(ncbp_peer_info_t));
    pthread_mutex_unlock(&cli->peers_lock);

    const char *mode_str = cli->mode == NCBP_MODE_SEND ? "send-only" :
                           cli->mode == NCBP_MODE_RECV ? "receive-only" : "send+receive";
    NCBP_INFO("Authenticated. Session=%u, Peers=%d, Mode=%s",
             cli->session_id, peer_count, mode_str);
    for (int i = 0; i < peer_count; i++)
        NCBP_INFO("  Peer: %s", peers[i].name);

    return 0;
}

static const char *peer_name_by_id(ncbp_client_t *cli, const uint8_t device_id[NCBP_DEVICE_ID_LEN])
{
    for (int i = 0; i < cli->peer_count; i++) {
        if (memcmp(cli->peers[i].device_id, device_id, NCBP_DEVICE_ID_LEN) == 0)
            return cli->peers[i].name;
    }
    return NULL;
}

static int name_in_list(const char *name, char list[][NCBP_MAX_DEVICE_NAME + 1], int count)
{
    for (int i = 0; i < count; i++) {
        if (strcasecmp(name, list[i]) == 0)
            return 1;
    }
    return 0;
}

static int resolve_send_targets(ncbp_client_t *cli,
                                uint8_t (*out)[NCBP_DEVICE_ID_LEN])
{
    int count = 0;
    pthread_mutex_lock(&cli->peers_lock);
    for (int i = 0; i < cli->peer_count && count < cli->send_to_count; i++) {
        if (name_in_list(cli->peers[i].name, cli->send_to, cli->send_to_count)) {
            memcpy(out[count], cli->peers[i].device_id, NCBP_DEVICE_ID_LEN);
            count++;
        }
    }
    pthread_mutex_unlock(&cli->peers_lock);
    return count;
}

static void handle_clip_notify(ncbp_client_t *cli, ncbp_msg_t *msg)
{
    if (cli->mode == NCBP_MODE_SEND) {
        NCBP_DEBUG("Ignoring CLIP_NOTIFY (send-only mode)");
        return;
    }

    if (cli->recv_from_count > 0) {
        pthread_mutex_lock(&cli->peers_lock);
        const char *sender = peer_name_by_id(cli, msg->header.device_id);
        int allowed = sender && name_in_list(sender, cli->recv_from, cli->recv_from_count);
        pthread_mutex_unlock(&cli->peers_lock);
        if (!allowed) {
            NCBP_DEBUG("Ignoring CLIP_NOTIFY (not in recv-from list)");
            return;
        }
    }

    uint8_t ct;
    uint8_t hash[NCBP_HASH_LEN];
    char *text = malloc(NCBP_MAX_PAYLOAD);
    if (!text) return;
    size_t text_len;

    if (ncbp_parse_clip(msg->payload, msg->payload_len, &ct, hash,
                       text, &text_len, NCBP_MAX_PAYLOAD) != 0) {
        NCBP_WARN("Invalid CLIP_NOTIFY");
        free(text);
        return;
    }

    NCBP_INFO("Clipboard from peer: %zu chars", text_len);

    cli->setting_clipboard = 1;
    memcpy(cli->last_clip_hash, hash, NCBP_HASH_LEN);
    ncbp_clipboard_set(text, text_len);
    cli->setting_clipboard = 0;

    if (cli->on_clip)
        cli->on_clip(text, text_len, msg->header.device_id, cli->callback_data);

    if (cli->interactive) {
        char preview[84];
        size_t plen = text_len > 80 ? 80 : text_len;
        memcpy(preview, text, plen);
        preview[plen] = '\0';
        if (text_len > 80) strcat(preview, "...");
        printf("\n[PASTE] %s\n", preview);
        fflush(stdout);
    }
    free(text);
}

static void handle_peer_event(ncbp_client_t *cli, ncbp_msg_t *msg)
{
    if (msg->header.type == NCBP_MSG_PEER_JOIN) {
        uint8_t peer_id[NCBP_DEVICE_ID_LEN];
        char name[NCBP_MAX_DEVICE_NAME + 1];
        if (ncbp_parse_peer_join(msg->payload, msg->payload_len,
                                peer_id, name, sizeof(name)) != 0)
            return;

        pthread_mutex_lock(&cli->peers_lock);
        if (cli->peer_count < NCBP_MAX_CLIENTS) {
            memcpy(cli->peers[cli->peer_count].device_id, peer_id, NCBP_DEVICE_ID_LEN);
            strncpy(cli->peers[cli->peer_count].name, name, NCBP_MAX_DEVICE_NAME);
            cli->peer_count++;
        }
        pthread_mutex_unlock(&cli->peers_lock);

        NCBP_INFO("Peer joined: %s", name);
        if (cli->interactive)
            printf("\n[+] Peer joined: %s\n", name);
        if (cli->on_peer)
            cli->on_peer(peer_id, name, 1, cli->callback_data);

    } else if (msg->header.type == NCBP_MSG_PEER_LEAVE) {
        uint8_t peer_id[NCBP_DEVICE_ID_LEN];
        memcpy(peer_id, msg->payload, NCBP_DEVICE_ID_LEN);

        char name[NCBP_MAX_DEVICE_NAME + 1] = "unknown";
        pthread_mutex_lock(&cli->peers_lock);
        for (int i = 0; i < cli->peer_count; i++) {
            if (memcmp(cli->peers[i].device_id, peer_id, NCBP_DEVICE_ID_LEN) == 0) {
                strncpy(name, cli->peers[i].name, NCBP_MAX_DEVICE_NAME);
                memmove(&cli->peers[i], &cli->peers[i + 1],
                        (cli->peer_count - i - 1) * sizeof(ncbp_peer_info_t));
                cli->peer_count--;
                break;
            }
        }
        pthread_mutex_unlock(&cli->peers_lock);

        NCBP_INFO("Peer left: %s", name);
        if (cli->interactive)
            printf("\n[-] Peer left: %s\n", name);
        if (cli->on_peer)
            cli->on_peer(peer_id, name, 0, cli->callback_data);
    }
}

static void *recv_thread_func(void *arg)
{
    ncbp_client_t *cli = arg;

    while (cli->running) {
        ncbp_msg_t *msg = ncbp_conn_read_msg(&cli->conn);
        if (!msg) {
            if (cli->running)
                NCBP_INFO("Server closed connection");
            cli->running = 0;
            break;
        }

        switch (msg->header.type) {
        case NCBP_MSG_CLIP_NOTIFY:
            handle_clip_notify(cli, msg);
            break;
        case NCBP_MSG_PING: {
            ncbp_msg_t *pong = ncbp_msg_pong(cli->device_id,
                                            msg->payload, cli->msg_counter++);
            if (pong) {
                ncbp_conn_write_msg(&cli->conn, pong);
                ncbp_msg_free(pong);
            }
            break;
        }
        case NCBP_MSG_PONG:
            break;
        case NCBP_MSG_PEER_JOIN:
        case NCBP_MSG_PEER_LEAVE:
            handle_peer_event(cli, msg);
            break;
        case NCBP_MSG_ERROR: {
            uint16_t code;
            char errmsg[512];
            ncbp_parse_error(msg->payload, msg->payload_len, &code, errmsg, sizeof(errmsg));
            NCBP_ERROR("Server error [%u]: %s", code, errmsg);
            break;
        }
        case NCBP_MSG_BYE:
            NCBP_INFO("Server sent BYE");
            cli->running = 0;
            break;
        default:
            NCBP_WARN("Unknown message type: 0x%02X", msg->header.type);
        }

        ncbp_msg_free(msg);
    }
    return NULL;
}

static void *clipboard_thread_func(void *arg)
{
    ncbp_client_t *cli = arg;

    if (cli->mode == NCBP_MODE_RECV) {
        NCBP_DEBUG("Clipboard monitor disabled (receive-only mode)");
        return NULL;
    }

    /* Seed the initial hash */
    char *initial = ncbp_clipboard_get();
    if (initial) {
        ncbp_sha256((uint8_t *)initial, strlen(initial), cli->last_clip_hash);
        free(initial);
    }

    while (cli->running) {
        usleep(500000); /* 500ms poll */
        if (!cli->running || cli->setting_clipboard)
            continue;

        char *text = ncbp_clipboard_get();
        if (!text) continue;

        size_t len = strlen(text);
        uint8_t hash[NCBP_HASH_LEN];
        ncbp_sha256((uint8_t *)text, len, hash);

        if (memcmp(hash, cli->last_clip_hash, NCBP_HASH_LEN) != 0) {
            memcpy(cli->last_clip_hash, hash, NCBP_HASH_LEN);
            ncbp_client_send_clip(cli, text, len);

            if (cli->interactive) {
                char preview[84];
                size_t plen = len > 80 ? 80 : len;
                memcpy(preview, text, plen);
                preview[plen] = '\0';
                if (cli->send_to_count > 0)
                    printf("[COPY sent → targeted] %s\n", preview);
                else
                    printf("[COPY sent → all] %s\n", preview);
                fflush(stdout);
            }
        }
        free(text);
    }
    return NULL;
}

int ncbp_client_send_clip(ncbp_client_t *cli, const char *text, size_t len)
{
    ncbp_msg_t *msg;

    if (cli->send_to_count > 0) {
        uint8_t targets[NCBP_MAX_CLIENTS][NCBP_DEVICE_ID_LEN];
        int tc = resolve_send_targets(cli, targets);
        if (tc == 0) {
            NCBP_DEBUG("No send-to targets connected, skipping");
            return 0;
        }
        msg = ncbp_msg_clip_targeted(cli->device_id, text, len,
                                     targets, tc, cli->msg_counter++);
    } else {
        msg = ncbp_msg_clip(cli->device_id, text, len, cli->msg_counter++);
    }

    if (!msg) return -1;
    int rc = ncbp_conn_write_msg(&cli->conn, msg);
    ncbp_msg_free(msg);
    if (rc == 0)
        NCBP_INFO("Sent CLIP: %zu chars", len);
    return rc;
}

int ncbp_client_run(ncbp_client_t *cli)
{
    cli->running = 1;

    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 2 * 1024 * 1024);
    pthread_create(&cli->recv_thread, &attr, recv_thread_func, cli);
    pthread_create(&cli->clip_thread, &attr, clipboard_thread_func, cli);
    pthread_attr_destroy(&attr);

    if (cli->interactive) {
        const char *mode_label = cli->mode == NCBP_MODE_SEND ? " [SEND ONLY]" :
                                 cli->mode == NCBP_MODE_RECV ? " [RECEIVE ONLY]" : "";
        printf("\nInteractive mode%s: type text and press Enter to send.\n", mode_label);
        printf("Commands:\n");
        printf("  /list                Show connected devices (numbered)\n");
        printf("  /send-to [args]      Set send targets (names, numbers, or 'all')\n");
        printf("  /recv-from [args]    Set receive filter (names, numbers, or 'all')\n");
        printf("  /peers               Same as /list\n");
        printf("  /filters             Show active filters\n");
        printf("  /mode                Show current mode\n");
        printf("  /quit                Disconnect\n\n");
        fflush(stdout);

        char line[4096];
        while (cli->running && fgets(line, sizeof(line), stdin)) {
            size_t len = strlen(line);
            if (len > 0 && line[len - 1] == '\n') line[--len] = '\0';
            if (len == 0) continue;

            if (strcmp(line, "/quit") == 0) break;

            if (strcmp(line, "/list") == 0 || strcmp(line, "/peers") == 0) {
                pthread_mutex_lock(&cli->peers_lock);
                if (cli->peer_count == 0) {
                    printf("  No peers connected\n");
                } else {
                    printf("  Connected devices:\n");
                    for (int i = 0; i < cli->peer_count; i++) {
                        int is_send = name_in_list(cli->peers[i].name,
                                                    cli->send_to, cli->send_to_count);
                        int is_recv = name_in_list(cli->peers[i].name,
                                                    cli->recv_from, cli->recv_from_count);
                        char tags[64] = "";
                        if (cli->send_to_count > 0 && is_send)
                            strcat(tags, " [send-to]");
                        if (cli->recv_from_count > 0 && is_recv)
                            strcat(tags, " [recv-from]");
                        printf("    %d) %s%s\n", i + 1, cli->peers[i].name, tags);
                    }
                }
                pthread_mutex_unlock(&cli->peers_lock);
                fflush(stdout);
                continue;
            }

            if (strcmp(line, "/mode") == 0) {
                const char *m = cli->mode == NCBP_MODE_SEND ? "send-only" :
                                cli->mode == NCBP_MODE_RECV ? "receive-only" : "send+receive";
                printf("  Mode: %s\n", m);
                fflush(stdout);
                continue;
            }

            if (strncmp(line, "/send-to", 8) == 0) {
                const char *arg = line + 8;
                while (*arg == ' ') arg++;

                if (strcasecmp(arg, "all") == 0) {
                    cli->send_to_count = 0;
                    printf("  Send-to: all peers (broadcast)\n");
                } else if (*arg == '\0') {
                    pthread_mutex_lock(&cli->peers_lock);
                    if (cli->peer_count == 0) {
                        printf("  No peers connected\n");
                        pthread_mutex_unlock(&cli->peers_lock);
                    } else {
                        printf("  Pick peers to send to (numbers separated by spaces, 'all' to clear):\n");
                        for (int i = 0; i < cli->peer_count; i++)
                            printf("    %d) %s\n", i + 1, cli->peers[i].name);
                        printf("  > ");
                        fflush(stdout);
                        pthread_mutex_unlock(&cli->peers_lock);
                        char pick[4096];
                        if (fgets(pick, sizeof(pick), stdin)) {
                            size_t plen = strlen(pick);
                            if (plen > 0 && pick[plen-1] == '\n') pick[--plen] = '\0';
                            if (strcasecmp(pick, "all") == 0) {
                                cli->send_to_count = 0;
                                printf("  Send-to: all peers (broadcast)\n");
                            } else {
                                cli->send_to_count = 0;
                                pthread_mutex_lock(&cli->peers_lock);
                                char *tok = strtok(pick, " ,");
                                while (tok && cli->send_to_count < NCBP_MAX_CLIENTS) {
                                    int num = atoi(tok);
                                    if (num >= 1 && num <= cli->peer_count) {
                                        strncpy(cli->send_to[cli->send_to_count++],
                                                cli->peers[num - 1].name, NCBP_MAX_DEVICE_NAME);
                                    }
                                    tok = strtok(NULL, " ,");
                                }
                                pthread_mutex_unlock(&cli->peers_lock);
                                if (cli->send_to_count > 0) {
                                    printf("  Send-to: ");
                                    for (int i = 0; i < cli->send_to_count; i++)
                                        printf("%s%s", cli->send_to[i],
                                               i < cli->send_to_count - 1 ? ", " : "");
                                    printf("\n");
                                } else {
                                    printf("  No valid selection. Send-to unchanged.\n");
                                }
                            }
                        }
                    }
                } else {
                    cli->send_to_count = 0;
                    char buf[4096];
                    strncpy(buf, arg, sizeof(buf) - 1);
                    buf[sizeof(buf) - 1] = '\0';

                    pthread_mutex_lock(&cli->peers_lock);
                    char *tok = strtok(buf, ", ");
                    while (tok && cli->send_to_count < NCBP_MAX_CLIENTS) {
                        while (*tok == ' ') tok++;
                        char *end = tok + strlen(tok) - 1;
                        while (end > tok && *end == ' ') *end-- = '\0';
                        if (*tok) {
                            int num = atoi(tok);
                            if (num >= 1 && num <= cli->peer_count)
                                strncpy(cli->send_to[cli->send_to_count++],
                                        cli->peers[num - 1].name, NCBP_MAX_DEVICE_NAME);
                            else
                                strncpy(cli->send_to[cli->send_to_count++],
                                        tok, NCBP_MAX_DEVICE_NAME);
                        }
                        tok = strtok(NULL, ", ");
                    }
                    pthread_mutex_unlock(&cli->peers_lock);

                    printf("  Send-to: ");
                    for (int i = 0; i < cli->send_to_count; i++)
                        printf("%s%s", cli->send_to[i],
                               i < cli->send_to_count - 1 ? ", " : "");
                    printf("\n");
                }
                fflush(stdout);
                continue;
            }

            if (strncmp(line, "/recv-from", 10) == 0) {
                const char *arg = line + 10;
                while (*arg == ' ') arg++;

                if (strcasecmp(arg, "all") == 0) {
                    cli->recv_from_count = 0;
                    printf("  Recv-from: all peers\n");
                } else if (*arg == '\0') {
                    pthread_mutex_lock(&cli->peers_lock);
                    if (cli->peer_count == 0) {
                        printf("  No peers connected\n");
                        pthread_mutex_unlock(&cli->peers_lock);
                    } else {
                        printf("  Pick peers to receive from (numbers separated by spaces, 'all' to clear):\n");
                        for (int i = 0; i < cli->peer_count; i++)
                            printf("    %d) %s\n", i + 1, cli->peers[i].name);
                        printf("  > ");
                        fflush(stdout);
                        pthread_mutex_unlock(&cli->peers_lock);
                        char pick[4096];
                        if (fgets(pick, sizeof(pick), stdin)) {
                            size_t plen = strlen(pick);
                            if (plen > 0 && pick[plen-1] == '\n') pick[--plen] = '\0';
                            if (strcasecmp(pick, "all") == 0) {
                                cli->recv_from_count = 0;
                                printf("  Recv-from: all peers\n");
                            } else {
                                cli->recv_from_count = 0;
                                pthread_mutex_lock(&cli->peers_lock);
                                char *tok = strtok(pick, " ,");
                                while (tok && cli->recv_from_count < NCBP_MAX_CLIENTS) {
                                    int num = atoi(tok);
                                    if (num >= 1 && num <= cli->peer_count) {
                                        strncpy(cli->recv_from[cli->recv_from_count++],
                                                cli->peers[num - 1].name, NCBP_MAX_DEVICE_NAME);
                                    }
                                    tok = strtok(NULL, " ,");
                                }
                                pthread_mutex_unlock(&cli->peers_lock);
                                if (cli->recv_from_count > 0) {
                                    printf("  Recv-from: ");
                                    for (int i = 0; i < cli->recv_from_count; i++)
                                        printf("%s%s", cli->recv_from[i],
                                               i < cli->recv_from_count - 1 ? ", " : "");
                                    printf("\n");
                                } else {
                                    printf("  No valid selection. Recv-from unchanged.\n");
                                }
                            }
                        }
                    }
                } else {
                    cli->recv_from_count = 0;
                    char buf[4096];
                    strncpy(buf, arg, sizeof(buf) - 1);
                    buf[sizeof(buf) - 1] = '\0';

                    pthread_mutex_lock(&cli->peers_lock);
                    char *tok = strtok(buf, ", ");
                    while (tok && cli->recv_from_count < NCBP_MAX_CLIENTS) {
                        while (*tok == ' ') tok++;
                        char *end = tok + strlen(tok) - 1;
                        while (end > tok && *end == ' ') *end-- = '\0';
                        if (*tok) {
                            int num = atoi(tok);
                            if (num >= 1 && num <= cli->peer_count)
                                strncpy(cli->recv_from[cli->recv_from_count++],
                                        cli->peers[num - 1].name, NCBP_MAX_DEVICE_NAME);
                            else
                                strncpy(cli->recv_from[cli->recv_from_count++],
                                        tok, NCBP_MAX_DEVICE_NAME);
                        }
                        tok = strtok(NULL, ", ");
                    }
                    pthread_mutex_unlock(&cli->peers_lock);

                    printf("  Recv-from: ");
                    for (int i = 0; i < cli->recv_from_count; i++)
                        printf("%s%s", cli->recv_from[i],
                               i < cli->recv_from_count - 1 ? ", " : "");
                    printf("\n");
                }
                fflush(stdout);
                continue;
            }

            if (strcmp(line, "/filters") == 0) {
                const char *m = cli->mode == NCBP_MODE_SEND ? "send-only" :
                                cli->mode == NCBP_MODE_RECV ? "receive-only" : "send+receive";
                printf("  Mode: %s\n", m);
                if (cli->send_to_count > 0) {
                    printf("  Send-to: ");
                    for (int i = 0; i < cli->send_to_count; i++)
                        printf("%s%s", cli->send_to[i],
                               i < cli->send_to_count - 1 ? ", " : "");
                    printf("\n");
                } else {
                    printf("  Send-to: all peers (broadcast)\n");
                }
                if (cli->recv_from_count > 0) {
                    printf("  Recv-from: ");
                    for (int i = 0; i < cli->recv_from_count; i++)
                        printf("%s%s", cli->recv_from[i],
                               i < cli->recv_from_count - 1 ? ", " : "");
                    printf("\n");
                } else {
                    printf("  Recv-from: all peers\n");
                }
                fflush(stdout);
                continue;
            }

            if (cli->mode == NCBP_MODE_RECV) {
                printf("[BLOCKED] Cannot send in receive-only mode\n");
                fflush(stdout);
                continue;
            }

            ncbp_client_send_clip(cli, line, len);
            ncbp_clipboard_set(line, len);
            ncbp_sha256((uint8_t *)line, len, cli->last_clip_hash);
            printf("[SENT] %s\n", line);
            fflush(stdout);
        }
    } else {
        /* Non-interactive: just wait for recv thread to finish */
        pthread_join(cli->recv_thread, NULL);
    }

    ncbp_client_disconnect(cli);
    return 0;
}

void ncbp_client_disconnect(ncbp_client_t *cli)
{
    if (!cli->running && cli->conn.fd < 0)
        return;

    cli->running = 0;

    /* Send BYE */
    ncbp_msg_t *bye = ncbp_msg_bye(cli->device_id, cli->msg_counter++);
    if (bye) {
        ncbp_conn_write_msg(&cli->conn, bye);
        ncbp_msg_free(bye);
    }

    if (cli->conn.ssl) {
        SSL_shutdown(cli->conn.ssl);
        SSL_free(cli->conn.ssl);
        cli->conn.ssl = NULL;
    }
    if (cli->conn.fd >= 0) {
        shutdown(cli->conn.fd, SHUT_RDWR);
        close(cli->conn.fd);
        cli->conn.fd = -1;
    }
    if (cli->ssl_ctx) {
        SSL_CTX_free(cli->ssl_ctx);
        cli->ssl_ctx = NULL;
    }

    pthread_mutex_destroy(&cli->peers_lock);
    NCBP_INFO("Disconnected");
}
