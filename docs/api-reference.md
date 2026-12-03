# libncbp API Reference

`libncbp.a` is the core NCBP static library. All NCBP binaries (CLI, GUI, mobile) link against it. You can link it into your own C or C++ applications to build custom NCBP clients or servers.

## Headers

Include the master header to pull in all declarations:

```c
#include <ncbp/ncbp.h>
```

Or include individual headers for specific functionality.

---

## protocol.h -- Wire Format and Constants

### Constants

| Constant             | Value       | Description                                |
|----------------------|-------------|--------------------------------------------|
| `NCBP_MAGIC`          | `0x4E42`   | Protocol magic bytes ("NB")                |
| `NCBP_VERSION`        | `0x01`     | Protocol version                           |
| `NCBP_HEADER_SIZE`    | `36`       | Fixed header size in bytes                 |
| `NCBP_MAX_PAYLOAD`    | `1048576`  | Maximum payload size (1 MiB)               |
| `NCBP_MAX_DEVICE_NAME`| `255`      | Maximum device name length                 |
| `NCBP_DEFAULT_PORT`   | `31337`    | Default TCP port                           |
| `NCBP_PING_INTERVAL`  | `30`       | Seconds between keepalive pings            |
| `NCBP_PONG_TIMEOUT`   | `10`       | Seconds to wait for pong response          |
| `NCBP_HELLO_TIMEOUT`  | `5`        | Seconds to wait for HELLO after connect    |
| `NCBP_BYE_TIMEOUT`    | `5`        | Seconds to wait for graceful disconnect    |
| `NCBP_MAX_CLIENTS`    | `50`       | Maximum concurrent client connections      |
| `NCBP_PSK_ITERATIONS` | `100000`   | PBKDF2 iteration count                     |
| `NCBP_PSK_DKLEN`      | `32`       | Derived key length in bytes                |
| `NCBP_DEVICE_ID_LEN`  | `16`       | Device identifier length in bytes          |
| `NCBP_HASH_LEN`       | `32`       | SHA-256 / HMAC output length               |
| `NCBP_NONCE_LEN`      | `16`       | Authentication nonce length                |
| `NCBP_PING_DATA_LEN`  | `8`        | Ping echo data length                      |
| `NCBP_PSK_SALT`       | `"NCBP-v1-salt"` | Fixed PBKDF2 salt                     |

### Enumerations

**Message types (`enum ncbp_msg_type`):**

| Value  | Name               | Direction       |
|--------|--------------------|-----------------|
| `0x01` | `NCBP_MSG_HELLO`    | Client to Server|
| `0x02` | `NCBP_MSG_WELCOME`  | Server to Client|
| `0x03` | `NCBP_MSG_CLIP`     | Client to Server|
| `0x04` | `NCBP_MSG_CLIP_NOTIFY` | Server to Clients |
| `0x05` | `NCBP_MSG_PING`     | Bidirectional   |
| `0x06` | `NCBP_MSG_PONG`     | Bidirectional   |
| `0x07` | `NCBP_MSG_PEER_JOIN`| Server to Clients |
| `0x08` | `NCBP_MSG_PEER_LEAVE`| Server to Clients |
| `0x09` | `NCBP_MSG_ERROR`    | Server to Client|
| `0x0A` | `NCBP_MSG_BYE`      | Bidirectional   |

**Error codes (`enum ncbp_error_code`):**

| Value    | Name                       | Meaning                      |
|----------|----------------------------|------------------------------|
| `0x0001` | `NCBP_ERR_AUTH_FAILED`      | PSK authentication failed    |
| `0x0002` | `NCBP_ERR_VERSION_MISMATCH` | Incompatible protocol version|
| `0x0003` | `NCBP_ERR_PAYLOAD_TOO_LARGE`| Payload exceeds 1 MiB limit  |
| `0x0004` | `NCBP_ERR_INVALID_MESSAGE`  | Malformed message            |
| `0x0005` | `NCBP_ERR_SERVER_FULL`      | Maximum client count reached |
| `0x0006` | `NCBP_ERR_INTERNAL_ERROR`   | Unspecified server error     |

**Content types (`enum ncbp_content_type`):**

| Value  | Name                    |
|--------|-------------------------|
| `0x01` | `NCBP_CONTENT_TEXT_PLAIN` |

**Flags (`enum ncbp_flag`):**

| Value    | Name              |
|----------|-------------------|
| `0x0001` | `NCBP_FLAG_ACK_REQ`|
| `0x0002` | `NCBP_FLAG_ACK_RSP`|
| `0x0004` | `NCBP_FLAG_ENCRYPT`|

### Types

```c
typedef struct {
    uint16_t magic;            /* 0x4E42 */
    uint8_t  version;          /* 0x01 */
    uint8_t  type;             /* ncbp_msg_type */
    uint16_t flags;            /* ncbp_flag bitmask */
    uint16_t msg_id;           /* sequence number */
    uint32_t payload_length;   /* bytes following the header */
    uint64_t timestamp;        /* milliseconds since UNIX epoch */
    uint8_t  device_id[16];    /* sender's device identifier */
} ncbp_header_t;
```

### Functions

```c
int ncbp_header_pack(const ncbp_header_t *h, uint8_t buf[NCBP_HEADER_SIZE]);
```
Serializes a header struct into a 36-byte network-order buffer. Returns 0 on success.

```c
int ncbp_header_unpack(const uint8_t buf[NCBP_HEADER_SIZE], ncbp_header_t *h);
```
Deserializes a 36-byte buffer into a header struct. Validates the magic value. Returns 0 on success, -1 if the magic is incorrect.

```c
uint64_t ncbp_timestamp_now(void);
```
Returns the current time as milliseconds since the UNIX epoch.

```c
void ncbp_generate_device_id(uint8_t out[NCBP_DEVICE_ID_LEN]);
```
Generates a 16-byte random device identifier using `ncbp_random_bytes()`.

---

## message.h -- Message Construction and Parsing

### Types

```c
typedef struct {
    ncbp_header_t header;
    uint8_t     *payload;      /* heap-allocated, may be NULL */
    size_t       payload_len;
} ncbp_msg_t;

typedef struct {
    uint8_t device_id[NCBP_DEVICE_ID_LEN];
    char    name[NCBP_MAX_DEVICE_NAME + 1];
} ncbp_peer_info_t;
```

### Message Lifecycle

All builder functions return a heap-allocated `ncbp_msg_t *`. The caller is responsible for freeing it:

```c
ncbp_msg_t *msg = ncbp_msg_clip(device_id, "hello", 5, msg_id);
/* use msg ... */
ncbp_msg_free(msg);
```

### Builder Functions

```c
ncbp_msg_t *ncbp_msg_alloc(uint8_t type, const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                          uint16_t msg_id, const uint8_t *payload, size_t payload_len);
```
Low-level allocator. Sets header fields and copies the payload.

```c
ncbp_msg_t *ncbp_msg_hello(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                          const char *device_name,
                          const uint8_t psk[NCBP_PSK_DKLEN],
                          uint16_t msg_id);
```
Builds a HELLO message. Generates a random nonce, computes HMAC-SHA256(PSK, nonce), and packs the auth hash, nonce, and device name into the payload.

```c
ncbp_msg_t *ncbp_msg_welcome(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                            uint32_t session_id,
                            const ncbp_peer_info_t *peers, int peer_count,
                            uint16_t msg_id);
```
Builds a WELCOME message containing the assigned session ID and the list of currently connected peers.

```c
ncbp_msg_t *ncbp_msg_clip(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                         const char *text, size_t text_len,
                         uint16_t msg_id);
```
Builds a CLIP message. Computes a SHA-256 hash of the content and embeds it in the payload alongside the content type and text.

```c
ncbp_msg_t *ncbp_msg_clip_targeted(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                                  const char *text, size_t text_len,
                                  uint8_t targets[][NCBP_DEVICE_ID_LEN],
                                  int target_count, uint16_t msg_id);
```
Builds a CLIP message with an optional list of target device IDs appended after the content. The server uses these to route the clip only to the specified peers. Backward compatible: clients that do not understand targeting ignore the extra bytes.

```c
ncbp_msg_t *ncbp_msg_clip_notify(const uint8_t source_device_id[NCBP_DEVICE_ID_LEN],
                                const char *text, size_t text_len,
                                uint16_t msg_id);
```
Builds a CLIP_NOTIFY message. Sent by the server to relay clipboard content. The device_id field contains the original sender's ID.

```c
ncbp_msg_t *ncbp_msg_ping(const uint8_t device_id[NCBP_DEVICE_ID_LEN], uint16_t msg_id);
```
Builds a PING message with 8 bytes of random data.

```c
ncbp_msg_t *ncbp_msg_pong(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                         const uint8_t ping_data[NCBP_PING_DATA_LEN],
                         uint16_t msg_id);
```
Builds a PONG message echoing back the ping data.

```c
ncbp_msg_t *ncbp_msg_peer_join(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                              const uint8_t peer_id[NCBP_DEVICE_ID_LEN],
                              const char *peer_name, uint16_t msg_id);
```
Builds a PEER_JOIN notification containing the new peer's ID and name.

```c
ncbp_msg_t *ncbp_msg_peer_leave(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                               const uint8_t departed_id[NCBP_DEVICE_ID_LEN],
                               uint16_t msg_id);
```
Builds a PEER_LEAVE notification.

```c
ncbp_msg_t *ncbp_msg_error(const uint8_t device_id[NCBP_DEVICE_ID_LEN],
                          uint16_t error_code, const char *error_msg,
                          uint16_t msg_id);
```
Builds an ERROR message with a code and human-readable description.

```c
ncbp_msg_t *ncbp_msg_bye(const uint8_t device_id[NCBP_DEVICE_ID_LEN], uint16_t msg_id);
```
Builds a BYE message for graceful disconnection.

```c
int ncbp_msg_pack(const ncbp_msg_t *msg, uint8_t **out, size_t *out_len);
```
Serializes a message (header + payload) into a contiguous buffer. The caller frees `*out`.

```c
void ncbp_msg_free(ncbp_msg_t *msg);
```
Frees a message and its payload.

### Parser Functions

```c
int ncbp_parse_hello(const uint8_t *payload, size_t len,
                    uint8_t auth_hash[NCBP_HASH_LEN],
                    uint8_t nonce[NCBP_NONCE_LEN],
                    char *name, size_t name_max);
```

```c
int ncbp_parse_welcome(const uint8_t *payload, size_t len,
                      uint32_t *session_id,
                      ncbp_peer_info_t *peers, int *peer_count, int max_peers);
```

```c
int ncbp_parse_clip(const uint8_t *payload, size_t len,
                   uint8_t *content_type,
                   uint8_t content_hash[NCBP_HASH_LEN],
                   char *text, size_t *text_len, size_t text_max);
```

```c
int ncbp_parse_clip_targets(const uint8_t *payload, size_t len,
                           uint8_t (*targets)[NCBP_DEVICE_ID_LEN],
                           int *target_count, int max_targets);
```

```c
int ncbp_parse_peer_join(const uint8_t *payload, size_t len,
                        uint8_t peer_id[NCBP_DEVICE_ID_LEN],
                        char *name, size_t name_max);
```

```c
int ncbp_parse_error(const uint8_t *payload, size_t len,
                    uint16_t *code, char *msg, size_t msg_max);
```

All parsers return 0 on success, -1 on failure. Output buffers must be pre-allocated by the caller.

---

## crypto.h -- Cryptographic Operations

All functions use OpenSSL internally.

```c
int ncbp_derive_psk(const char *passphrase, uint8_t out[NCBP_PSK_DKLEN]);
```
Derives a 32-byte pre-shared key from a passphrase using PBKDF2-HMAC-SHA256 with the fixed salt `"NCBP-v1-salt"` and 100,000 iterations. Returns 0 on success.

```c
int ncbp_compute_auth_hash(const uint8_t psk[NCBP_PSK_DKLEN],
                          const uint8_t nonce[NCBP_NONCE_LEN],
                          uint8_t out[NCBP_HASH_LEN]);
```
Computes HMAC-SHA256(PSK, nonce) for use in HELLO authentication.

```c
int ncbp_verify_auth_hash(const uint8_t psk[NCBP_PSK_DKLEN],
                         const uint8_t nonce[NCBP_NONCE_LEN],
                         const uint8_t auth_hash[NCBP_HASH_LEN]);
```
Verifies an authentication hash using constant-time comparison (`CRYPTO_memcmp`). Returns 0 if valid, -1 otherwise.

```c
int ncbp_sha256(const uint8_t *data, size_t len, uint8_t out[NCBP_HASH_LEN]);
```
Computes the SHA-256 digest of arbitrary data.

```c
SSL_CTX *ncbp_tls_server_ctx(const char *cert_path, const char *key_path);
```
Creates an OpenSSL server context configured for TLS 1.3. Loads the certificate and private key from the given paths.

```c
SSL_CTX *ncbp_tls_client_ctx(void);
```
Creates an OpenSSL client context. Does not verify the server certificate (suitable for self-signed certs).

```c
int ncbp_generate_self_signed_cert(const char *cert_path, const char *key_path);
```
Generates a 2048-bit RSA key pair and a self-signed X.509 certificate. Writes PEM files to the given paths. Returns 0 on success.

```c
int ncbp_random_bytes(uint8_t *buf, size_t len);
```
Fills a buffer with cryptographically secure random bytes via OpenSSL's `RAND_bytes()`.

---

## io.h -- Connection I/O

### Types

```c
typedef struct {
    int   fd;     /* TCP socket file descriptor */
    SSL  *ssl;    /* OpenSSL handle, NULL for plaintext */
} ncbp_conn_t;
```

### Functions

```c
int ncbp_conn_read(ncbp_conn_t *conn, uint8_t *buf, size_t len);
```
Reads exactly `len` bytes from the connection. Handles partial reads internally. Uses SSL_read when `conn->ssl` is set, otherwise `read()`. Returns 0 on success, -1 on error or EOF.

```c
int ncbp_conn_write(ncbp_conn_t *conn, const uint8_t *buf, size_t len);
```
Writes exactly `len` bytes. Returns 0 on success, -1 on error.

```c
ncbp_msg_t *ncbp_conn_read_msg(ncbp_conn_t *conn);
```
Reads one framed NCBP message: first the 36-byte header, then the payload. Returns a heap-allocated message. The caller frees it with `ncbp_msg_free()`. Returns NULL on error.

```c
int ncbp_conn_write_msg(ncbp_conn_t *conn, const ncbp_msg_t *msg);
```
Writes one framed NCBP message (header + payload). Returns 0 on success.

---

## server.h -- Server

### Types

```c
typedef struct {
    uint8_t         device_id[NCBP_DEVICE_ID_LEN];
    char            device_name[NCBP_MAX_DEVICE_NAME + 1];
    ncbp_conn_t      conn;
    uint32_t        session_id;
    int             authenticated;
    int             active;
    uint16_t        msg_counter;
    pthread_t       thread;
} ncbp_client_slot_t;

typedef struct {
    char            host[256];
    int             port;
    uint8_t         psk[NCBP_PSK_DKLEN];
    uint8_t         device_id[NCBP_DEVICE_ID_LEN];
    int             use_tls;
    SSL_CTX        *ssl_ctx;
    int             listen_fd;
    ncbp_client_slot_t clients[NCBP_MAX_CLIENTS];
    int             client_count;
    pthread_mutex_t clients_lock;
    uint32_t        session_counter;
    volatile int    running;
} ncbp_server_t;
```

### Functions

```c
int ncbp_server_init(ncbp_server_t *srv, const char *host, int port,
                    const char *passphrase, int use_tls,
                    const char *cert_path, const char *key_path);
```
Initializes the server. Derives the PSK from the passphrase, sets up TLS if enabled (auto-generates certs if paths are NULL), and binds the listening socket. Returns 0 on success.

```c
int ncbp_server_start(ncbp_server_t *srv);
```
Enters the accept loop. Blocks until `ncbp_server_stop()` is called. Each accepted connection is handled in a new thread. Returns 0 when the server shuts down cleanly.

```c
void ncbp_server_stop(ncbp_server_t *srv);
```
Sets `srv->running = 0`, closes the listen socket, and disconnects all clients.

```c
int ncbp_server_broadcast(ncbp_server_t *srv, const ncbp_msg_t *msg,
                         const uint8_t *exclude_device_id);
```
Sends a message to all authenticated clients except the one matching `exclude_device_id` (may be NULL to send to all).

---

## client.h -- Client

### Types

```c
typedef enum {
    NCBP_MODE_BOTH = 0,   /* Send and receive */
    NCBP_MODE_SEND = 1,   /* Send only */
    NCBP_MODE_RECV = 2,   /* Receive only */
} ncbp_client_mode_t;

typedef void (*ncbp_clip_callback_t)(const char *text, size_t len,
                                    const uint8_t source_id[NCBP_DEVICE_ID_LEN],
                                    void *user_data);

typedef void (*ncbp_peer_callback_t)(const uint8_t peer_id[NCBP_DEVICE_ID_LEN],
                                    const char *name, int joined,
                                    void *user_data);
```

The `ncbp_client_t` struct contains connection state, threading handles, peer lists, callbacks, and filter arrays. Key fields:

| Field             | Type                 | Description                            |
|-------------------|----------------------|----------------------------------------|
| `server_host`     | `char[256]`          | Server hostname or IP                  |
| `server_port`     | `int`                | Server port                            |
| `device_name`     | `char[256]`          | This client's display name             |
| `mode`            | `ncbp_client_mode_t`  | Operating mode                         |
| `send_to`         | `char[][256]`        | Names to send to (empty = all)         |
| `send_to_count`   | `int`                | Number of send-to filter entries       |
| `recv_from`       | `char[][256]`        | Names to receive from (empty = all)    |
| `recv_from_count` | `int`                | Number of recv-from filter entries     |
| `on_clip`         | `ncbp_clip_callback_t`| Called when a clip is received          |
| `on_peer`         | `ncbp_peer_callback_t`| Called when a peer joins or leaves     |
| `callback_data`   | `void *`             | Passed to callbacks                    |
| `interactive`     | `int`                | Enable interactive command mode        |
| `peers`           | `ncbp_peer_info_t[]`  | Current peer list                      |
| `peer_count`      | `int`                | Number of connected peers              |
| `peers_lock`      | `pthread_mutex_t`    | Mutex for peer list access             |
| `running`         | `volatile int`       | Set to 0 to stop                       |
| `session_id`      | `uint32_t`           | Assigned by server in WELCOME          |

### Functions

```c
int ncbp_client_init(ncbp_client_t *cli, const char *server_host, int server_port,
                    const char *passphrase, const char *device_name, int use_tls);
```
Initializes the client. Derives the PSK, generates a device ID, and sets up TLS if enabled. Returns 0 on success.

```c
int ncbp_client_connect(ncbp_client_t *cli);
```
Connects to the server, performs the TLS handshake (if enabled), sends HELLO, and waits for WELCOME. Populates `session_id` and the initial peer list. Returns 0 on success.

```c
int ncbp_client_send_clip(ncbp_client_t *cli, const char *text, size_t len);
```
Sends clipboard content to the server. If `send_to_count > 0`, uses targeted delivery; otherwise broadcasts to all peers. Returns 0 on success.

```c
int ncbp_client_run(ncbp_client_t *cli);
```
Starts the receive thread and clipboard monitoring thread. If `interactive` is set, reads commands from stdin. Blocks until the client disconnects or is stopped. Returns 0.

```c
void ncbp_client_disconnect(ncbp_client_t *cli);
```
Sends a BYE message, stops all threads, and closes the connection.

---

## clipboard.h -- System Clipboard

```c
char *ncbp_clipboard_get(void);
```
Returns a heap-allocated string with the current system clipboard content, or NULL on failure. The caller must `free()` the result. Auto-detects the clipboard tool (xclip, xsel, wl-paste, pbpaste).

```c
int ncbp_clipboard_set(const char *text, size_t len);
```
Sets the system clipboard content. Returns 0 on success. Auto-detects the clipboard tool (xclip, xsel, wl-copy, pbcopy).

---

## discovery.h -- mDNS Service Discovery

### Constants

| Constant           | Value                | Description                     |
|--------------------|----------------------|---------------------------------|
| `NCBP_MDNS_ADDR`   | `"224.0.0.251"`     | mDNS multicast group            |
| `NCBP_MDNS_PORT`   | `5353`              | mDNS port                       |
| `NCBP_SERVICE_TYPE` | `"_ncbp._tcp.local."`| DNS-SD service type             |

### Types

```c
typedef struct {
    char     name[256];        /* Service instance name */
    char     host[256];        /* Hostname */
    uint32_t ip;               /* IPv4 address (network order) */
    uint16_t port;             /* NCBP port */
    int      psk_required;     /* Whether the server requires a passphrase */
    int      version;          /* Protocol version */
} ncbp_discovered_server_t;

typedef struct {
    int      sock;             /* Multicast UDP socket */
    char     service_name[256];
    char     hostname[256];
    uint32_t ip;
    uint16_t port;
    int      psk_required;
    int      running;
} ncbp_announcer_t;
```

### Functions

```c
int ncbp_announcer_init(ncbp_announcer_t *a, const char *name,
                       uint16_t port, int psk_required);
```
Initializes an mDNS announcer. Creates a multicast UDP socket and resolves the local IP address. Returns 0 on success.

```c
int ncbp_announcer_send(ncbp_announcer_t *a);
```
Sends one mDNS announcement packet containing PTR, SRV, TXT, and A records. The server typically calls this periodically (every 60 seconds).

```c
void ncbp_announcer_close(ncbp_announcer_t *a);
```
Closes the announcer socket.

```c
int ncbp_discover(ncbp_discovered_server_t *servers, int max_servers,
                 int timeout_sec);
```
Sends an mDNS PTR query for `_ncbp._tcp.local.` and listens for responses. Populates the `servers` array with discovered instances. Returns the number of servers found, or -1 on error.

---

## log.h -- Logging

### Log Levels

| Level            | Value | Macro          |
|------------------|-------|----------------|
| `NCBP_LOG_DEBUG`  | 0     | `NCBP_DEBUG(...)` |
| `NCBP_LOG_INFO`   | 1     | `NCBP_INFO(...)`  |
| `NCBP_LOG_WARN`   | 2     | `NCBP_WARN(...)`  |
| `NCBP_LOG_ERROR`  | 3     | `NCBP_ERROR(...)` |

### Functions

```c
void ncbp_log_set_level(enum ncbp_log_level level);
```
Sets the minimum log level. Messages below this level are suppressed. Default is `NCBP_LOG_INFO`.

```c
void ncbp_log_write(enum ncbp_log_level level, const char *fmt, ...);
```
Writes a timestamped log message to stderr if the given level meets or exceeds the current threshold.

### Convenience Macros

```c
NCBP_DEBUG("connection from %s:%d", host, port);
NCBP_INFO("server started on port %d", port);
NCBP_WARN("client timeout for session #%u", sid);
NCBP_ERROR("TLS handshake failed: %s", err);
```

---

## Usage Example

A minimal program that connects to an NCBP server, sends a clipboard message, and disconnects:

```c
#include <ncbp/ncbp.h>
#include <stdio.h>
#include <string.h>

static void on_clip(const char *text, size_t len,
                    const uint8_t source_id[NCBP_DEVICE_ID_LEN],
                    void *user_data)
{
    (void)source_id; (void)user_data;
    printf("Received: %.*s\n", (int)len, text);
}

int main(void)
{
    ncbp_log_set_level(NCBP_LOG_INFO);

    ncbp_client_t cli;
    if (ncbp_client_init(&cli, "192.168.1.100", NCBP_DEFAULT_PORT,
                        "my-passphrase", "MyApp", 1) != 0) {
        fprintf(stderr, "init failed\n");
        return 1;
    }

    cli.on_clip = on_clip;
    cli.interactive = 0;

    if (ncbp_client_connect(&cli) != 0) {
        fprintf(stderr, "connect failed\n");
        return 1;
    }

    printf("Connected, session #%u\n", cli.session_id);

    const char *msg = "Hello from my custom app!";
    ncbp_client_send_clip(&cli, msg, strlen(msg));

    /* Run until Ctrl-C */
    ncbp_client_run(&cli);

    ncbp_client_disconnect(&cli);
    return 0;
}
```

Compile and link:

```bash
gcc my_app.c -I/path/to/include -L/path/to/build -lncbp -lssl -lcrypto -lpthread -o my_app
```
