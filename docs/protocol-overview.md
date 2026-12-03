# Protocol Overview

This document is a readable overview of the NCBP wire protocol. For the complete formal specification with every field and edge case, see [RFC_NCBP.md](../RFC_NCBP.md).

---

## What is NCBP

NCBP (Network ClipBoard Protocol) is a custom binary application-layer protocol purpose-built for real-time clipboard synchronization across devices on a local network. It runs over TCP with mandatory TLS 1.3 encryption.

NCBP is not a wrapper around HTTP, WebSocket, or any other protocol. It defines its own binary framing, message types, authentication scheme, and content integrity checks. This gives it a small footprint, low latency, and precise control over the wire format.

---

## Wire Format

Every NCBP message consists of a fixed 36-byte header followed by a variable-length payload.

### Header Layout

![NCBP Wire Format](diagrams/header_format.png)

| Offset | Size | Field | Description |
|--------|------|-------|-------------|
| 0 | 2 bytes | Magic | Protocol identifier. Always `0x4E42` ("NB" in ASCII). |
| 2 | 1 byte | Version | Protocol version. Currently `0x01`. |
| 3 | 1 byte | Type | Message type (see table below). |
| 4 | 2 bytes | Flags | Bitfield for message options. |
| 6 | 2 bytes | Message ID | Sequence number set by the sender. |
| 8 | 4 bytes | Payload Length | Length of the payload in bytes. Maximum 1,048,576 (1 MiB). |
| 12 | 8 bytes | Timestamp | Unix timestamp in milliseconds when the message was created. |
| 20 | 16 bytes | Device ID | Unique identifier of the sending device (randomly generated). |

All multi-byte integers are encoded in **network byte order** (big-endian).

The payload immediately follows the header. Its structure depends on the message type.

---

## Message Types

![NCBP Message Types](diagrams/message_types.png)

NCBP defines 10 active message types and 3 reserved types for a future feature (Secret Send).

### Active Messages

| Code | Name | Direction | Description |
|------|------|-----------|-------------|
| `0x01` | HELLO | Client to Server | Authentication request. Contains the device name, a random nonce, and an HMAC-SHA256 proof of the pre-shared key. |
| `0x02` | WELCOME | Server to Client | Authentication accepted. Contains a session ID and the list of currently connected peers (device IDs and names). |
| `0x03` | CLIP | Client to Server | Clipboard content. Contains a content type, SHA-256 hash, the text, and optional target device IDs. |
| `0x04` | CLIP_NOTIFY | Server to Client(s) | Relayed clipboard content. Sent to all connected clients (or targeted subset) except the sender. Same payload structure as CLIP. |
| `0x05` | PING | Server to Client | Keepalive probe. Contains 8 bytes of random data. |
| `0x06` | PONG | Client to Server | Keepalive response. Echoes back the 8 bytes from the PING. |
| `0x07` | PEER_JOIN | Server to Client(s) | Notification that a new peer has connected. Contains the new peer's device ID and name. |
| `0x08` | PEER_LEAVE | Server to Client(s) | Notification that a peer has disconnected. Contains the departing peer's device ID. |
| `0x09` | ERROR | Server to Client | Error notification. Contains an error code and a human-readable message. |
| `0x0A` | BYE | Bidirectional | Graceful disconnect. No payload. Either side may send it to initiate a clean shutdown. |

### Reserved Messages (Secret Send -- designed, not yet implemented)

| Code | Name | Direction | Description |
|------|------|-----------|-------------|
| `0x0B` | SECURE_SEND | Client to Server | End-to-end encrypted message for a single target. |
| `0x0C` | SECURE_RECV | Server to Client | Delivery of an encrypted message. |
| `0x0D` | SECURE_ACK | Client to Server | Delivery acknowledgment. |

Codes `0x0E` through `0xFF` are reserved for future use.

---

## Connection Sequence

![Authentication Sequence](diagrams/auth_sequence.png)

A client connecting to an NCBP server goes through these steps:

**Step 1: TCP Connection**

The client opens a TCP connection to the server on port 31337 (default).

**Step 2: TLS Handshake**

A TLS 1.3 handshake establishes an encrypted channel. The server presents its certificate (self-signed by default). After this point, all data is encrypted.

**Step 3: HELLO**

The client sends a HELLO message:

```
HELLO payload:
  auth_hash  (32 bytes)  -- HMAC-SHA256(PSK, nonce)
  nonce      (16 bytes)  -- random bytes
  name_len   (1 byte)    -- length of device name
  name       (variable)  -- device name string
```

**Step 4: WELCOME or ERROR**

The server verifies the HMAC. On success:

```
WELCOME payload:
  session_id  (4 bytes)   -- assigned session ID
  peer_count  (2 bytes)   -- number of connected peers
  for each peer:
    device_id (16 bytes)  -- peer's device ID
    name_len  (1 byte)    -- length of peer name
    name      (variable)  -- peer name string
```

On failure, the server sends ERROR with code `0x0001` (AUTH_FAILED) and closes the connection.

**Step 5: Session Active**

The client is now authenticated and receives PEER_JOIN/PEER_LEAVE notifications and CLIP_NOTIFY messages. It can send CLIP messages at any time.

**Step 6: Disconnect**

Either side sends BYE. The server broadcasts PEER_LEAVE to remaining clients and closes the connection.

---

## Clipboard Sync Sequence

![Clipboard Sync Flow](diagrams/clip_sync_flow.png)

Once connected, clipboard synchronization works as follows:

**Sending:**

1. The client's clipboard monitor thread detects that the system clipboard has changed (by comparing SHA-256 hashes).
2. The client builds a CLIP message with the clipboard text, its SHA-256 hash, content type (`0x01` for plain text), and optional target device IDs.
3. The CLIP is sent to the server over the TLS connection.

**Receiving:**

1. The server receives the CLIP, extracts the content and optional target list.
2. If targets are specified, the server sends CLIP_NOTIFY only to those targets. Otherwise, it broadcasts to all connected clients except the sender.
3. Each receiving client's recv thread reads the CLIP_NOTIFY, verifies the content hash, checks the recv-from filter, and writes the text to the local system clipboard.

---

## Targeted Send

![Targeted Send](diagrams/targeted_send.png)

By default, clipboard content is broadcast to all connected peers. Targeted send restricts delivery to specific recipients.

### How It Works

The target list is an optional extension appended after the content in the CLIP payload:

```
CLIP payload (targeted):
  content_type   (1 byte)
  content_hash   (32 bytes)
  content_length (4 bytes)
  content        (content_length bytes)
  target_count   (1 byte)              -- number of targets (0 = broadcast)
  targets        (target_count * 16)   -- device IDs of intended recipients
```

The server reads `target_count`. If it is greater than zero, the server iterates the target device IDs and sends CLIP_NOTIFY only to those connected clients whose device IDs match. Non-targeted peers never see the message.

### Backward Compatibility

Clients that do not understand targeting stop reading after `content_length` bytes and ignore any trailing data. This means older clients can coexist with newer ones on the same server. When an older client sends a CLIP without targets, the server broadcasts it to everyone as before.

---

## Error Handling

The server sends ERROR messages when it cannot process a client's request. Each error includes a 16-bit code and a human-readable message.

| Code | Name | Trigger |
|------|------|---------|
| `0x0001` | AUTH_FAILED | HELLO contained an invalid HMAC. Wrong passphrase or corrupted message. |
| `0x0002` | VERSION_MISMATCH | Client sent a protocol version the server does not support. |
| `0x0003` | PAYLOAD_TOO_LARGE | A message exceeded the 1 MiB payload limit. |
| `0x0004` | INVALID_MESSAGE | A message had a malformed header or unrecognized type. |
| `0x0005` | SERVER_FULL | The server has reached its maximum client count (default 50). |
| `0x0006` | INTERNAL_ERROR | An unexpected server-side error occurred. |

After sending an ERROR for AUTH_FAILED, VERSION_MISMATCH, or SERVER_FULL, the server closes the connection. For other errors, the connection may remain open depending on the severity.

---

## Keepalive

The server sends PING messages to each connected client at a fixed interval (default 30 seconds). The PING contains 8 bytes of random data:

```
PING payload:
  ping_data (8 bytes) -- random bytes
```

The client must respond with a PONG echoing the same 8 bytes:

```
PONG payload:
  ping_data (8 bytes) -- copied from the PING
```

If the server does not receive a PONG within 10 seconds of sending a PING, it considers the client disconnected and cleans up the session. This handles network failures and unresponsive clients without waiting for TCP timeouts.

---

## Protocol Constants

| Constant | Value | Description |
|----------|-------|-------------|
| Magic | `0x4E42` | Protocol identifier ("NB") |
| Version | `0x01` | Current protocol version |
| Default port | `31337` | TCP port for NCBP connections |
| Header size | 36 bytes | Fixed header length |
| Max payload | 1,048,576 bytes | 1 MiB maximum payload |
| Max clients | 50 | Maximum simultaneous connections |
| Ping interval | 30 seconds | Time between PING messages |
| Pong timeout | 10 seconds | Maximum wait for PONG response |
| Hello timeout | 5 seconds | Maximum wait for HELLO after TLS handshake |
| Device ID length | 16 bytes | Random device identifier |
| PSK iterations | 100,000 | PBKDF2 iteration count |
| PSK key length | 32 bytes | Derived key size (256 bits) |

---

## Further Reading

- [RFC_NCBP.md](../RFC_NCBP.md) -- the complete protocol specification in RFC format, including wire diagrams, worked examples, and the Secret Send extension.
- [architecture.md](architecture.md) -- system architecture, threading model, and library structure.
- [security.md](security.md) -- threat model, cryptographic details, and best practices.
