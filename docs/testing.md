# Testing NCBP

NCBP includes a comprehensive test suite covering protocol serialization, cryptographic operations, message construction and parsing, and full server-client integration.

## Running Tests

### Direct Execution

```bash
cd build
./ncbp-tests
```

### Via CTest

```bash
cd build
ctest --verbose
```

### Expected Output

```
NCBP Test Suite
==============

[Protocol]
  test_header_pack_unpack                            PASS
  test_header_invalid_magic                          PASS
  test_timestamp                                     PASS
  test_device_id_generation                          PASS

[Crypto]
  test_psk_derivation                                PASS
  test_psk_deterministic                             PASS
  test_auth_hash_verify                              PASS
  test_auth_hash_wrong_psk                           PASS
  test_sha256                                        PASS

[Messages]
  test_hello_roundtrip                               PASS
  test_welcome_roundtrip                             PASS
  test_clip_roundtrip                                PASS
  test_clip_hash_integrity                           PASS
  test_clip_unicode                                  PASS
  test_ping_pong                                     PASS
  test_peer_join_roundtrip                           PASS
  test_error_roundtrip                               PASS
  test_bye                                           PASS

[Integration]
  test_server_client_connect                         PASS
  test_server_auth_failure                           PASS
  test_clip_broadcast                                PASS
  test_peer_join_notification                        PASS

==============
Results: 22/22 passed
```

## Test Categories

### Protocol Tests (4 tests)

| Test                        | Verifies                                                |
|-----------------------------|---------------------------------------------------------|
| `test_header_pack_unpack`   | 36-byte header serialization and deserialization roundtrip. All fields (magic, version, type, flags, msg_id, payload_length, timestamp, device_id) survive a pack-then-unpack cycle. |
| `test_header_invalid_magic` | Unpacking a buffer with an incorrect magic value (not 0x4E42) returns an error rather than silently accepting corrupted data. |
| `test_timestamp`            | `ncbp_timestamp_now()` returns a non-zero millisecond-precision UNIX timestamp and successive calls are non-decreasing. |
| `test_device_id_generation` | `ncbp_generate_device_id()` produces a 16-byte random identifier, and two successive calls produce different values. |

### Crypto Tests (5 tests)

| Test                     | Verifies                                                   |
|--------------------------|------------------------------------------------------------|
| `test_psk_derivation`    | `ncbp_derive_psk()` with a known passphrase produces a 32-byte key using PBKDF2-HMAC-SHA256 with the fixed salt `"NCBP-v1-salt"` and 100,000 iterations. The output is non-zero. |
| `test_psk_deterministic` | The same passphrase always produces the same PSK. Two calls with identical input yield identical 32-byte output. |
| `test_auth_hash_verify`  | `ncbp_compute_auth_hash()` produces an HMAC-SHA256 over a nonce, and `ncbp_verify_auth_hash()` accepts the result when given the same PSK and nonce. |
| `test_auth_hash_wrong_psk` | `ncbp_verify_auth_hash()` rejects an authentication hash when verified against a different PSK than the one used to produce it. |
| `test_sha256`            | `ncbp_sha256()` produces a correct 32-byte digest for a known input string. |

### Message Tests (9 tests)

| Test                     | Verifies                                                   |
|--------------------------|------------------------------------------------------------|
| `test_hello_roundtrip`   | A HELLO message can be built with `ncbp_msg_hello()`, packed to wire format, and parsed back with `ncbp_parse_hello()`. The device name, auth hash, and nonce survive the roundtrip. |
| `test_welcome_roundtrip` | A WELCOME message with a session ID and a list of peers can be built, packed, and parsed back. Session ID and all peer names and device IDs are preserved. |
| `test_clip_roundtrip`    | A CLIP message carrying text content can be built with `ncbp_msg_clip()`, packed, and parsed with `ncbp_parse_clip()`. Content type, text, and length are preserved. |
| `test_clip_hash_integrity` | The SHA-256 content hash embedded in a CLIP message matches a fresh hash of the content, verifying that the hash was computed correctly during message construction. |
| `test_clip_unicode`      | A CLIP message correctly handles multi-byte UTF-8 content without truncation or corruption. |
| `test_ping_pong`         | PING and PONG messages can be built. PONG echoes back the 8-byte ping data from the original PING. |
| `test_peer_join_roundtrip` | A PEER_JOIN message carries a peer's device ID and name, and both survive a build-pack-parse roundtrip. |
| `test_error_roundtrip`   | An ERROR message carries a 16-bit error code and a human-readable string, both preserved through the roundtrip. |
| `test_bye`               | A BYE message can be built. The header type is NCBP_MSG_BYE and the payload is empty. |

### Integration Tests (4 tests)

| Test                        | Verifies                                                |
|-----------------------------|---------------------------------------------------------|
| `test_server_client_connect` | A server can be initialized, a client can connect to it over TCP (without TLS), perform a HELLO/WELCOME handshake, and both sides see the connection as established. |
| `test_server_auth_failure`  | A client that sends the wrong passphrase receives an ERROR message with code `NCBP_ERR_AUTH_FAILED` and the connection is terminated by the server. |
| `test_clip_broadcast`       | When one client sends a CLIP message, the server broadcasts a CLIP_NOTIFY to all other connected clients. The receiving client sees the correct text content. |
| `test_peer_join_notification` | When a second client connects, the first client receives a PEER_JOIN notification containing the new client's device name and device ID. |

## Test Framework

NCBP uses a minimal built-in test framework defined in `tests/test_main.c`. No external test libraries are required.

### Defining a Test

```c
TEST(test_my_feature)
{
    int result = some_function();
    ASSERT_EQ(result, 0);

    char *output = another_function();
    ASSERT(output != NULL);
    ASSERT_STR_EQ(output, "expected");
    free(output);

    return 0;  /* 0 = pass */
}
```

### Available Assertions

| Macro                    | Purpose                                      |
|--------------------------|----------------------------------------------|
| `ASSERT(cond)`           | Fails if `cond` is false                     |
| `ASSERT_EQ(a, b)`        | Fails if `a != b`                            |
| `ASSERT_NE(a, b)`        | Fails if `a == b`                            |
| `ASSERT_MEM_EQ(a, b, n)` | Fails if first `n` bytes of `a` and `b` differ |
| `ASSERT_STR_EQ(a, b)`    | Fails if strings `a` and `b` are not equal   |

All assertions print the failed expression, file name, and line number on failure.

### Registering a Test

Add a `RUN_TEST(test_my_feature)` call in the `main()` function of `tests/test_main.c`:

```c
printf("\n[My Category]\n");
RUN_TEST(test_my_feature);
```

### Test File Organization

Tests are organized into files by category, included directly into `test_main.c`:

```c
#include "test_protocol.c"
#include "test_message.c"
#include "test_integration.c"
```

To add a new test file, create `tests/test_new_category.c`, write your `TEST()` functions in it, add `#include "test_new_category.c"` to `test_main.c`, and register each test with `RUN_TEST()` in `main()`.

## Writing Integration Tests

Integration tests start real server and client instances in-process. The typical pattern:

1. Initialize a server on a high ephemeral port with TLS disabled (for test simplicity).
2. Start the server in a background thread.
3. Initialize and connect one or more clients.
4. Perform operations (send clips, check peer lists).
5. Verify results with assertions.
6. Disconnect clients and stop the server.

```c
TEST(test_my_integration)
{
    ncbp_server_t srv;
    ASSERT_EQ(ncbp_server_init(&srv, "127.0.0.1", 0, "test-pass", 0, NULL, NULL), 0);
    /* port 0 lets the OS pick an available port */

    /* start server in background thread */
    pthread_t srv_thread;
    pthread_create(&srv_thread, NULL, server_func, &srv);

    /* connect a client */
    ncbp_client_t cli;
    ASSERT_EQ(ncbp_client_init(&cli, "127.0.0.1", srv.port, "test-pass", "TestClient", 0), 0);
    ASSERT_EQ(ncbp_client_connect(&cli), 0);

    /* ... test logic ... */

    ncbp_client_disconnect(&cli);
    ncbp_server_stop(&srv);
    pthread_join(srv_thread, NULL);
    return 0;
}
```

## Test Coverage

The current test suite covers:

- Wire protocol: header serialization for all field types (integers, arrays, timestamps).
- Cryptography: PSK derivation determinism, HMAC authentication, SHA-256 hashing.
- Message lifecycle: construction, packing, and parsing for all 10 message types.
- Content integrity: SHA-256 hash verification on clipboard content.
- Unicode: multi-byte UTF-8 handling in clipboard messages.
- Server auth: both successful and failed authentication flows.
- Broadcast: server-side clip relay to multiple clients.
- Peer presence: join notification delivery.

### Not Yet Covered

The following areas are designed and implemented but do not yet have automated tests:

- TLS encrypted connections (tests use plaintext for simplicity)
- mDNS service discovery
- Targeted clip delivery (send-to filter)
- Client-side recv-from filtering
- Interactive commands
- Clipboard system integration (platform-dependent)
- Secret Send (not yet implemented)
