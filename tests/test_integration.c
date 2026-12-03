#include "ncbp/ncbp.h"
#include <pthread.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/tcp.h>

#define TEST_PORT 31337
#define TEST_PASS "integration-test"

static ncbp_server_t test_srv;
static volatile int server_ready = 0;

static void *server_thread(void *arg)
{
    (void)arg;
    server_ready = 1;
    ncbp_server_start(&test_srv);
    return NULL;
}

static int start_test_server(void)
{
    if (ncbp_server_init(&test_srv, "127.0.0.1", TEST_PORT, TEST_PASS, 0, NULL, NULL) != 0)
        return -1;
    pthread_t tid;
    server_ready = 0;
    pthread_create(&tid, NULL, server_thread, NULL);
    pthread_detach(tid);
    /* Wait for server to be ready */
    while (!server_ready) usleep(10000);
    usleep(100000);
    return 0;
}

static void stop_test_server(void)
{
    ncbp_server_stop(&test_srv);
    usleep(100000);
}

static int raw_connect(ncbp_conn_t *conn, const char *name, const char *pass,
                       uint8_t dev_id[NCBP_DEVICE_ID_LEN])
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;

    struct sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port = htons(TEST_PORT),
    };
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        close(fd);
        return -1;
    }

    conn->fd = fd;
    conn->ssl = NULL;

    ncbp_generate_device_id(dev_id);
    uint8_t psk[NCBP_PSK_DKLEN];
    ncbp_derive_psk(pass, psk);

    ncbp_msg_t *hello = ncbp_msg_hello(dev_id, name, psk, 1);
    if (!hello) return -1;
    ncbp_conn_write_msg(conn, hello);
    ncbp_msg_free(hello);

    ncbp_msg_t *resp = ncbp_conn_read_msg(conn);
    if (!resp) return -1;

    int type = resp->header.type;
    ncbp_msg_free(resp);
    return type == NCBP_MSG_WELCOME ? 0 : -1;
}

static void raw_close(ncbp_conn_t *conn)
{
    if (conn->fd >= 0) {
        shutdown(conn->fd, SHUT_RDWR);
        close(conn->fd);
        conn->fd = -1;
    }
}

TEST(test_server_client_connect)
{
    if (start_test_server() != 0) return 1;

    ncbp_conn_t conn;
    uint8_t dev_id[NCBP_DEVICE_ID_LEN];
    int rc = raw_connect(&conn, "TestClient", TEST_PASS, dev_id);
    raw_close(&conn);
    stop_test_server();

    ASSERT_EQ(rc, 0);
    return 0;
}

TEST(test_server_auth_failure)
{
    if (start_test_server() != 0) return 1;

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port = htons(TEST_PORT),
    };
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    connect(fd, (struct sockaddr *)&addr, sizeof(addr));

    ncbp_conn_t conn = { .fd = fd, .ssl = NULL };
    uint8_t dev_id[NCBP_DEVICE_ID_LEN];
    ncbp_generate_device_id(dev_id);
    uint8_t bad_psk[NCBP_PSK_DKLEN];
    ncbp_derive_psk("wrong-password", bad_psk);

    ncbp_msg_t *hello = ncbp_msg_hello(dev_id, "BadClient", bad_psk, 1);
    ncbp_conn_write_msg(&conn, hello);
    ncbp_msg_free(hello);

    ncbp_msg_t *resp = ncbp_conn_read_msg(&conn);
    int is_error = resp && resp->header.type == NCBP_MSG_ERROR;

    uint16_t code = 0;
    if (is_error) {
        char errmsg[256];
        ncbp_parse_error(resp->payload, resp->payload_len, &code, errmsg, sizeof(errmsg));
    }
    ncbp_msg_free(resp);
    raw_close(&conn);
    stop_test_server();

    ASSERT(is_error);
    ASSERT_EQ(code, NCBP_ERR_AUTH_FAILED);
    return 0;
}

TEST(test_clip_broadcast)
{
    if (start_test_server() != 0) return 1;

    ncbp_conn_t conn_a, conn_b;
    uint8_t id_a[NCBP_DEVICE_ID_LEN], id_b[NCBP_DEVICE_ID_LEN];

    ASSERT_EQ(raw_connect(&conn_a, "Client-A", TEST_PASS, id_a), 0);
    ASSERT_EQ(raw_connect(&conn_b, "Client-B", TEST_PASS, id_b), 0);

    /* A gets PEER_JOIN for B */
    ncbp_msg_t *join = ncbp_conn_read_msg(&conn_a);
    ASSERT(join != NULL);
    ASSERT_EQ(join->header.type, NCBP_MSG_PEER_JOIN);
    ncbp_msg_free(join);

    /* A sends CLIP */
    const char *text = "Hello from A!";
    ncbp_msg_t *clip = ncbp_msg_clip(id_a, text, strlen(text), 10);
    ncbp_conn_write_msg(&conn_a, clip);
    ncbp_msg_free(clip);

    /* B receives CLIP_NOTIFY */
    ncbp_msg_t *notify = ncbp_conn_read_msg(&conn_b);
    ASSERT(notify != NULL);
    ASSERT_EQ(notify->header.type, NCBP_MSG_CLIP_NOTIFY);

    uint8_t ct;
    uint8_t hash[NCBP_HASH_LEN];
    char parsed[1024];
    size_t parsed_len;
    ASSERT_EQ(ncbp_parse_clip(notify->payload, notify->payload_len,
                             &ct, hash, parsed, &parsed_len, sizeof(parsed)), 0);
    ASSERT_STR_EQ(parsed, text);
    ASSERT_MEM_EQ(notify->header.device_id, id_a, NCBP_DEVICE_ID_LEN);

    ncbp_msg_free(notify);
    raw_close(&conn_a);
    raw_close(&conn_b);
    stop_test_server();
    return 0;
}

TEST(test_peer_join_notification)
{
    if (start_test_server() != 0) return 1;

    ncbp_conn_t conn_a, conn_b;
    uint8_t id_a[NCBP_DEVICE_ID_LEN], id_b[NCBP_DEVICE_ID_LEN];

    ASSERT_EQ(raw_connect(&conn_a, "Client-A", TEST_PASS, id_a), 0);
    ASSERT_EQ(raw_connect(&conn_b, "Client-B", TEST_PASS, id_b), 0);

    ncbp_msg_t *msg = ncbp_conn_read_msg(&conn_a);
    ASSERT(msg != NULL);
    ASSERT_EQ(msg->header.type, NCBP_MSG_PEER_JOIN);

    uint8_t peer_id[NCBP_DEVICE_ID_LEN];
    char name[256];
    ASSERT_EQ(ncbp_parse_peer_join(msg->payload, msg->payload_len,
                                  peer_id, name, sizeof(name)), 0);
    ASSERT_STR_EQ(name, "Client-B");
    ASSERT_MEM_EQ(peer_id, id_b, NCBP_DEVICE_ID_LEN);

    ncbp_msg_free(msg);
    raw_close(&conn_a);
    raw_close(&conn_b);
    stop_test_server();
    return 0;
}
