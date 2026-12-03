# Network ClipBoard Protocol (NCBP)

## RFC: NCBP/1.0 — Network ClipBoard Protocol

**Status:** Experimental  
**Category:** Standards Track  
**Author:** NetClipboard Project  
**Date:** November 2026  
**Version:** 1.0  

---

## Abstract

The Network ClipBoard Protocol (NCBP) enables real-time clipboard
synchronization across devices on a shared network. NCBP defines a
client-server architecture where a central relay server accepts
clipboard content from connected clients and broadcasts updates to
all other authenticated peers. The protocol operates over TCP with
mandatory TLS encryption and Pre-Shared Key (PSK) authentication.

---

## Table of Contents

1. [Introduction](#1-introduction)
2. [Terminology](#2-terminology)
3. [Protocol Overview](#3-protocol-overview)
4. [Transport Layer](#4-transport-layer)
5. [Message Format](#5-message-format)
6. [Message Types](#6-message-types)
7. [Payload Structures](#7-payload-structures)
8. [Connection Lifecycle](#8-connection-lifecycle)
9. [State Machine](#9-state-machine)
10. [Keepalive Mechanism](#10-keepalive-mechanism)
11. [Error Handling](#11-error-handling)
12. [Service Discovery](#12-service-discovery)
13. [Security Considerations](#13-security-considerations)
14. [IANA Considerations](#14-iana-considerations)
15. [References](#15-references)

---

## 1. Introduction

Modern workflows span multiple devices — laptops, desktops, phones,
and tablets. Copying text on one device and pasting it on another
currently requires third-party cloud services, which introduce
latency, privacy concerns, and internet dependency.

NCBP solves this by providing a lightweight, LAN-optimized protocol
for clipboard synchronization that:

- Operates entirely within the local network (no cloud dependency)
- Uses strong encryption (TLS 1.3) for all clipboard data in transit
- Authenticates peers via Pre-Shared Keys
- Supports automatic server discovery via mDNS/DNS-SD
- Minimizes latency through persistent TCP connections

### 1.1 Scope

This specification (v1.0) covers plain text clipboard content only.
Future versions MAY extend the protocol to support images, rich text,
files, and other MIME types.

### 1.2 Goals

- Sub-100ms clipboard propagation on a LAN
- Zero-configuration discovery
- End-to-end encryption of clipboard content
- Support for heterogeneous device networks
- Graceful handling of device join/leave

### 1.3 Non-Goals

- Internet/WAN clipboard sync (out of scope for v1)
- Conflict resolution for simultaneous edits
- Clipboard history or versioning
- File transfer beyond text content

---

## 2. Terminology

The key words "MUST", "MUST NOT", "REQUIRED", "SHALL", "SHALL NOT",
"SHOULD", "SHOULD NOT", "RECOMMENDED", "MAY", and "OPTIONAL" in
this document are to be interpreted as described in RFC 2119.

- **NCBP Server**: The central relay node that accepts client
  connections and broadcasts clipboard updates.
- **NCBP Client**: A device that connects to the server, sends
  clipboard updates, and receives broadcasts.
- **Peer**: Any NCBP client connected to the same server.
- **PSK**: Pre-Shared Key — a secret passphrase known to all
  authorized devices.
- **Clip**: A unit of clipboard content transmitted via the protocol.
- **Device ID**: A 128-bit (16-byte) universally unique identifier
  assigned to each client.
- **Session**: The period from a successful HELLO/WELCOME exchange
  to disconnection.

---

## 3. Protocol Overview

```
+----------+          +------------+          +----------+
| Client A | -------> | NCBP Server | -------> | Client B |
| (copy)   |  CLIP    |  (relay)   | CLIP_    | (paste)  |
|          |          |            | NOTIFY   |          |
+----------+          +------------+          +----------+
                           |
                           +-----> +----------+
                           |       | Client C |
                           +-----> | (paste)  |
                                   +----------+
```

1. All clients establish persistent TCP+TLS connections to the server.
2. When a user copies text on Client A, the client sends a CLIP
   message to the server.
3. The server broadcasts a CLIP_NOTIFY to all other connected clients.
4. Each receiving client updates its local clipboard.

---

## 4. Transport Layer

### 4.1 TCP

NCBP operates over TCP (RFC 793). Implementations MUST use TCP as the
transport protocol.

### 4.2 Default Port

The default port for NCBP is **31337/tcp**. Implementations SHOULD
allow configuration of an alternate port.

### 4.3 TLS

All NCBP connections MUST be encrypted using TLS 1.3 (RFC 8446) or
later. Implementations MUST NOT fall back to unencrypted TCP in
production use.

The TLS layer MUST be established before any NCBP messages are
exchanged. The NCBP handshake (HELLO/WELCOME) occurs within the
encrypted TLS channel.

#### 4.3.1 PSK Authentication

NCBP uses a Pre-Shared Key model for TLS authentication:

1. All devices in a clipboard group share a common passphrase.
2. The passphrase is used to derive authentication material using
   PBKDF2-HMAC-SHA256 with a minimum of 100,000 iterations.
3. During the NCBP HELLO, the client proves knowledge of the PSK
   by sending HMAC-SHA256(PSK, nonce).
4. The server verifies the HMAC before granting session access.

The PSK derivation:
```
salt = "NCBP-v1-salt"
psk = PBKDF2-HMAC-SHA256(passphrase, salt, iterations=100000, dklen=32)
```

### 4.4 Connection Parameters

- **TCP Keepalive**: Implementations SHOULD enable TCP keepalive.
- **TCP_NODELAY**: Implementations SHOULD set TCP_NODELAY to
  minimize clipboard propagation latency.
- **Maximum Message Size**: 1,048,576 bytes (1 MiB). Messages
  exceeding this size MUST be rejected with error PAYLOAD_TOO_LARGE.

---

## 5. Message Format

All NCBP messages use a fixed-size binary header followed by a
variable-length payload.

### 5.1 Header Format (36 bytes)

```
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|         Magic (0x4E42)        |   Version     |     Type      |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|             Flags             |          Message ID           |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                       Payload Length                          |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                                                               |
|                     Timestamp (64-bit)                        |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                                                               |
|                                                               |
|                     Device ID (128-bit)                       |
|                                                               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

### 5.2 Header Fields

| Field          | Offset | Size    | Description                                   |
|----------------|--------|---------|-----------------------------------------------|
| Magic          | 0      | 2 bytes | Protocol identifier: 0x4E42 ("NB")            |
| Version        | 2      | 1 byte  | Protocol version (0x01 for NCBP/1.0)           |
| Type           | 3      | 1 byte  | Message type (see Section 6)                  |
| Flags          | 4      | 2 bytes | Bitfield flags (see Section 5.3)              |
| Message ID     | 6      | 2 bytes | Sequence number (wraps at 65535)              |
| Payload Length  | 8      | 4 bytes | Length of payload in bytes (big-endian)        |
| Timestamp      | 12     | 8 bytes | Unix epoch milliseconds (big-endian)          |
| Device ID      | 20     | 16 bytes| UUID of the sending device                    |

Total header size: **36 bytes**

All multi-byte integer fields are in **network byte order (big-endian)**.

### 5.3 Flags

```
 0                   1
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|A|R|E|          Reserved       |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

| Bit | Name     | Description                              |
|-----|----------|------------------------------------------|
| 0   | ACK_REQ  | Sender requests acknowledgment           |
| 1   | ACK_RSP  | This message is an acknowledgment        |
| 2   | ENCRYPT  | Payload is additionally encrypted (future)|
| 3-15| Reserved | MUST be zero                             |

---

## 6. Message Types

| Value | Name        | Direction        | Description                          |
|-------|-------------|------------------|--------------------------------------|
| 0x01  | HELLO       | Client → Server  | Authentication request               |
| 0x02  | WELCOME     | Server → Client  | Authentication accepted              |
| 0x03  | CLIP        | Client → Server  | Clipboard content update             |
| 0x04  | CLIP_NOTIFY | Server → Client  | Broadcast clipboard to peers         |
| 0x05  | PING        | Bidirectional    | Keepalive request                    |
| 0x06  | PONG        | Bidirectional    | Keepalive response                   |
| 0x07  | PEER_JOIN   | Server → Client  | New peer connected                   |
| 0x08  | PEER_LEAVE  | Server → Client  | Peer disconnected                    |
| 0x09  | ERROR       | Server → Client  | Error notification                   |
| 0x0A  | BYE         | Bidirectional    | Graceful disconnect                  |
| 0x0B  | SECURE_SEND | Client → Server  | E2E encrypted direct message         |
| 0x0C  | SECURE_RECV | Server → Client  | Forwarded encrypted direct message   |
| 0x0D  | SECURE_ACK  | Bidirectional    | Delivery/read receipt for secret      |

---

## 7. Payload Structures

### 7.1 HELLO (0x01)

Sent by the client immediately after TLS handshake.

```
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                                                               |
|                     PSK Auth Hash (32 bytes)                  |
|                           ...                                 |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                                                               |
|                     Nonce (16 bytes)                          |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|       Device Name Length      |     Device Name (UTF-8) ...  |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

| Field             | Size       | Description                              |
|-------------------|------------|------------------------------------------|
| PSK Auth Hash     | 32 bytes   | HMAC-SHA256(PSK, nonce)                  |
| Nonce             | 16 bytes   | Cryptographically random nonce           |
| Device Name Length| 2 bytes    | Length of device name in bytes            |
| Device Name       | Variable   | UTF-8 encoded device name (max 255 bytes)|

### 7.2 WELCOME (0x02)

Sent by the server upon successful authentication.

```
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                       Session ID                              |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|         Peer Count            |        Peer List ...          |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

Each peer entry in the peer list:

| Field             | Size       | Description                    |
|-------------------|------------|--------------------------------|
| Device ID         | 16 bytes   | Peer's UUID                    |
| Device Name Length| 2 bytes    | Length of device name           |
| Device Name       | Variable   | UTF-8 device name              |

### 7.3 CLIP (0x03)

Sent by a client when its clipboard content changes.

```
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
| Content Type  |                                               |
+-+-+-+-+-+-+-+-+                                               |
|                     Content Hash (32 bytes)                   |
|                           ...                                 |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                       Content Length                           |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                       Content (UTF-8) ...                     |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

| Field          | Size       | Description                              |
|----------------|------------|------------------------------------------|
| Content Type   | 1 byte     | 0x01 = text/plain (v1.0 only)            |
| Content Hash   | 32 bytes   | SHA-256 of the content bytes             |
| Content Length  | 4 bytes    | Length of content in bytes                |
| Content        | Variable   | The clipboard text (UTF-8)               |

### 7.4 CLIP_NOTIFY (0x04)

Server broadcasts to all peers except the sender. The payload format
is identical to CLIP (Section 7.3). The header's Device ID field
contains the **originating** device's ID.

### 7.5 PING (0x05)

```
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                     Ping Data (8 bytes)                       |
|                                                               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

| Field     | Size    | Description                             |
|-----------|---------|-----------------------------------------|
| Ping Data | 8 bytes | Opaque data to be echoed in PONG        |

### 7.6 PONG (0x06)

```
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                     Pong Data (8 bytes)                       |
|                                                               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

| Field     | Size    | Description                             |
|-----------|---------|-----------------------------------------|
| Pong Data | 8 bytes | Echoed data from PING                   |

### 7.7 PEER_JOIN (0x07)

Broadcast when a new peer joins.

| Field             | Size       | Description              |
|-------------------|------------|--------------------------|
| Device ID         | 16 bytes   | New peer's UUID          |
| Device Name Length| 2 bytes    | Length of device name     |
| Device Name       | Variable   | UTF-8 device name        |

### 7.8 PEER_LEAVE (0x08)

Broadcast when a peer disconnects.

| Field     | Size     | Description              |
|-----------|----------|--------------------------|
| Device ID | 16 bytes | Departed peer's UUID     |

### 7.9 ERROR (0x09)

| Field           | Size     | Description              |
|-----------------|----------|--------------------------|
| Error Code      | 2 bytes  | Numeric error code       |
| Message Length   | 2 bytes  | Length of error message   |
| Error Message    | Variable | UTF-8 error description  |

### 7.10 BYE (0x0A)

No payload. The header alone signals graceful disconnect. After
sending BYE, the sender MUST NOT send further messages and SHOULD
close the connection after a reasonable timeout (5 seconds).

### 7.11 SECURE_SEND (0x0B)

Sent by a client to deliver end-to-end encrypted content to a
specific target peer. The server routes it to the target without
being able to decrypt the payload. This enables secure credential
sharing, secret distribution, and private messaging.

```
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                                                               |
|                   Target Device ID (16 bytes)                 |
|                                                               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|    Flags      |                 TTL (seconds)                 |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                                                               |
|              Ephemeral Public Key (32 bytes)                  |
|                        X25519                                 |
|                                                               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                       Nonce (12 bytes)                        |
|                                               +-+-+-+-+-+-+-+-+
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+               |
|                   Ciphertext Length                            |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                   Ciphertext (AES-256-GCM) ...                |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                   Auth Tag (16 bytes)                         |
|                                                               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

| Field              | Size      | Description                                       |
|--------------------|-----------|---------------------------------------------------|
| Target Device ID   | 16 bytes  | Recipient's UUID — server routes to this peer      |
| Flags              | 1 byte    | See flags table below                              |
| TTL                | 4 bytes   | Seconds until undelivered message expires (0=never)|
| Ephemeral Pub Key  | 32 bytes  | Sender's per-message X25519 public key             |
| Nonce              | 12 bytes  | AES-256-GCM nonce (unique per message)             |
| Ciphertext Length   | 4 bytes   | Length of encrypted content in bytes                |
| Ciphertext         | Variable  | AES-256-GCM encrypted plaintext                   |
| Auth Tag           | 16 bytes  | GCM authentication tag                             |

**Flags:**

| Bit | Name            | Description                                        |
|-----|-----------------|----------------------------------------------------|
| 0   | BURN_AFTER_READ | Recipient MUST wipe key material after first decrypt|
| 1   | REQUIRE_ACK     | Sender expects SECURE_ACK on delivery/read         |
| 2   | HIGH_SENSITIVITY| Recipient SHOULD display only, not paste to clipboard|
| 3-7 | Reserved       | MUST be zero                                        |

**Key derivation:** The sender generates a fresh X25519 ephemeral
keypair per message and derives the encryption key as:

```
shared_secret = X25519(ephemeral_private, recipient_public_key)
encryption_key = HKDF-SHA256(
    ikm   = shared_secret,
    salt  = "NCBP-secret-send",
    info  = sender_device_id || target_device_id,
    dklen = 32
)
```

The recipient's long-term X25519 public key is distributed in
PEER_JOIN and WELCOME messages.

**Server behavior:** The server reads ONLY the Target Device ID.
If the target is connected, the server wraps the payload unchanged
into a SECURE_RECV and forwards it. If the target is not connected,
the server queues the message until the TTL expires, then drops it.
The server MUST NOT log, inspect, or modify the ciphertext.

### 7.12 SECURE_RECV (0x0C)

The server forwards SECURE_SEND payloads to the target peer using
this message type. The payload is identical to SECURE_SEND. The
header's Device ID field contains the **original sender's** Device ID.

### 7.13 SECURE_ACK (0x0D)

Delivery and read receipt for secure messages.

```
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                                                               |
|              Original Sender Device ID (16 bytes)             |
|                                                               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|       Original Message ID     |    Status     |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

| Field                    | Size    | Description                        |
|--------------------------|---------|------------------------------------|
| Original Sender Device ID| 16 bytes| Who sent the SECURE_SEND           |
| Original Message ID      | 2 bytes | Message ID of the SECURE_SEND      |
| Status                   | 1 byte  | Delivery status code               |

**Status codes:**

| Value | Name      | Description                                 |
|-------|-----------|---------------------------------------------|
| 0x01  | DELIVERED | Server confirms target is connected          |
| 0x02  | READ      | Recipient successfully decrypted the message |
| 0x03  | EXPIRED   | TTL elapsed before delivery                  |
| 0x04  | REJECTED  | Recipient declined the message               |

---

## 8. Connection Lifecycle

### 8.1 Connection Establishment

1. Client resolves server address (via mDNS or configuration).
2. Client opens TCP connection to server on port 31337.
3. TLS 1.3 handshake completes.
4. Client sends HELLO with PSK authentication material.
5. Server validates the PSK hash:
   - If valid: sends WELCOME with session info and peer list.
   - If invalid: sends ERROR (AUTH_FAILED) and closes connection.
6. Server broadcasts PEER_JOIN to all existing peers.
7. Session is now ACTIVE.

### 8.2 Clipboard Exchange

1. Client detects local clipboard change.
2. Client computes SHA-256 hash of new content.
3. If hash differs from last sent hash, client sends CLIP.
4. Server receives CLIP, validates payload.
5. Server broadcasts CLIP_NOTIFY to all peers except sender.
6. Receiving clients update their local clipboard.

### 8.3 Graceful Disconnect

1. Client sends BYE message.
2. Server removes client from peer list.
3. Server broadcasts PEER_LEAVE to remaining peers.
4. Both sides close the TLS/TCP connection.

### 8.4 Ungraceful Disconnect

If a client disconnects without BYE (crash, network failure):

1. Server detects via TCP keepalive or PING timeout.
2. Server removes client from peer list.
3. Server broadcasts PEER_LEAVE to remaining peers.

---

## 9. State Machine

### 9.1 Client States

```
                    +---------------+
                    | DISCONNECTED  |
                    +-------+-------+
                            |
                      [TCP connect]
                            |
                    +-------v-------+
                    |   CONNECTED   |
                    +-------+-------+
                            |
                      [send HELLO]
                            |
                    +-------v-------+
                    | AUTHENTICATING|
                    +-------+-------+
                           / \
                [WELCOME] /   \ [ERROR]
                         /     \
                +-------v--+ +--v-----------+
                |  ACTIVE   | | DISCONNECTED |
                +-------+---+ +--------------+
                        |
              [BYE / error / timeout]
                        |
                +-------v-------+
                | DISCONNECTED  |
                +---------------+
```

### 9.2 Server States (per client)

```
                    +---------------+
                    |   LISTENING   |
                    +-------+-------+
                            |
                      [TCP accept]
                            |
                    +-------v-------+
                    |   CONNECTED   |
                    +-------+-------+
                            |
                      [recv HELLO]
                            |
                    +-------v-------+
                    | AUTHENTICATING|
                    +-------+-------+
                           / \
                [PSK OK]  /   \ [PSK FAIL]
                         /     \
                +-------v--+ +--v--------+
                |  ACTIVE   | |  CLOSED   |
                +-------+---+ +----------+
                        |
              [BYE / error / timeout]
                        |
                +-------v-------+
                |    CLOSED     |
                +---------------+
```

---

## 10. Keepalive Mechanism

### 10.1 PING/PONG

- The server SHOULD send PING to each client every **30 seconds**.
- Clients MUST respond to PING with PONG within **10 seconds**.
- If no PONG is received within 10 seconds, the server SHOULD
  consider the client disconnected.
- Clients MAY also send PING to the server to verify connectivity.

### 10.2 Timing

| Parameter        | Value     | Description                     |
|------------------|-----------|---------------------------------|
| PING Interval    | 30 sec    | Time between server PINGs       |
| PONG Timeout     | 10 sec    | Max wait for PONG response      |
| HELLO Timeout    | 5 sec     | Max wait for HELLO after connect|
| BYE Timeout      | 5 sec     | Max wait after BYE before close |

---

## 11. Error Handling

### 11.1 Error Codes

| Code   | Name              | Description                            |
|--------|-------------------|----------------------------------------|
| 0x0001 | AUTH_FAILED       | PSK authentication failed              |
| 0x0002 | VERSION_MISMATCH  | Unsupported protocol version           |
| 0x0003 | PAYLOAD_TOO_LARGE | Message exceeds maximum size            |
| 0x0004 | INVALID_MESSAGE   | Malformed or unexpected message         |
| 0x0005 | SERVER_FULL       | Server at maximum client capacity       |
| 0x0006 | INTERNAL_ERROR    | Server internal error                  |

### 11.2 Error Recovery

- On AUTH_FAILED: Client MUST NOT retry with the same PSK without
  user intervention. Rate limiting of 3 attempts per minute SHOULD
  be enforced.
- On VERSION_MISMATCH: Client MAY downgrade if it supports the
  server's version.
- On PAYLOAD_TOO_LARGE: Client SHOULD truncate or skip the content.
- On INVALID_MESSAGE: Receiver SHOULD log and ignore the message.
- On SERVER_FULL: Client SHOULD retry with exponential backoff.

---

## 12. Service Discovery

### 12.1 mDNS/DNS-SD

NCBP servers SHOULD announce their presence using DNS-SD (RFC 6763)
over mDNS (RFC 6762).

**Service Type:** `_ncbp._tcp.local.`

**TXT Record Fields:**

| Key     | Description                        | Example    |
|---------|------------------------------------|------------|
| version | NCBP protocol version               | "1"        |
| name    | Human-readable server name         | "HomeNet"  |
| psk     | Whether PSK is required            | "true"     |

### 12.2 Discovery Flow

1. Client sends mDNS query for `_ncbp._tcp.local.`.
2. Server responds with SRV record (hostname + port) and TXT record.
3. Client resolves hostname to IP via mDNS A/AAAA record.
4. Client connects to resolved address and port.

### 12.3 Example mDNS Records

```
_ncbp._tcp.local.  SRV  0 0 31337 ncbp-server.local.
_ncbp._tcp.local.  TXT  "version=1" "name=HomeNet" "psk=true"
ncbp-server.local.  A   192.168.1.100
```

---

## 13. Security Considerations

### 13.1 Threat Model

NCBP assumes a trusted local network with the following threats:

- **Eavesdropping**: Mitigated by mandatory TLS 1.3.
- **Impersonation**: Mitigated by PSK authentication.
- **Replay attacks**: Mitigated by nonce in HELLO and TLS replay
  protection.
- **Clipboard exfiltration**: Mitigated by PSK — only devices with
  the shared secret can join.

### 13.2 PSK Management

- PSKs SHOULD be at least 8 characters with mixed case, digits,
  and symbols.
- PSKs MUST be transmitted out-of-band (not over NCBP itself).
- Implementations SHOULD store PSKs in OS-level secure storage
  (keychain, credential manager).
- PSKs SHOULD be rotatable without restarting the server.

### 13.3 Content Security

- Clipboard content is transmitted in cleartext within the TLS
  tunnel. No additional encryption is applied in v1.0.
- Implementations SHOULD NOT log clipboard content to disk.
- Implementations SHOULD clear sensitive clipboard content from
  memory after a configurable timeout.

### 13.4 Rate Limiting

- Servers SHOULD rate-limit CLIP messages to prevent flooding
  (RECOMMENDED: 10 messages per second per client).
- Servers SHOULD rate-limit failed authentication attempts
  (RECOMMENDED: 3 per minute per IP).

### 13.5 Denial of Service

- Servers SHOULD enforce a maximum number of concurrent clients
  (RECOMMENDED default: 50).
- Servers MUST reject payloads exceeding 1 MiB.

---

## 14. IANA Considerations

This document requests the following IANA assignments:

### 14.1 Port Number

- **Service Name:** ncbp
- **Transport Protocol:** TCP
- **Port Number:** 31337
- **Description:** Network ClipBoard Protocol
- **Reference:** This document

### 14.2 Service Name for DNS-SD

- **Service Type:** _ncbp._tcp
- **Description:** Network ClipBoard Protocol service discovery

### 14.3 Message Type Registry

A new registry "NCBP Message Types" should be established with the
initial values from Section 6. Values 0x00 and 0x0E-0xFF are
reserved for future use. New assignments require Standards Action.

---

## 15. References

### 15.1 Normative References

- RFC 793  — Transmission Control Protocol
- RFC 2119 — Key words for use in RFCs
- RFC 6762 — Multicast DNS
- RFC 6763 — DNS-Based Service Discovery
- RFC 8446 — The Transport Layer Security (TLS) Protocol Version 1.3

### 15.2 Informative References

- RFC 7322 — RFC Style Guide
- RFC 8174 — Ambiguity of Uppercase vs Lowercase in RFC 2119

---

## Appendix A: Protocol Constants

```
MAGIC           = 0x4E42
VERSION         = 0x01
HEADER_SIZE     = 36 bytes
MAX_PAYLOAD     = 1,048,576 bytes (1 MiB)
MAX_DEVICE_NAME = 255 bytes
DEFAULT_PORT    = 31337
PING_INTERVAL   = 30 seconds
PONG_TIMEOUT    = 10 seconds
HELLO_TIMEOUT   = 5 seconds
BYE_TIMEOUT     = 5 seconds
MAX_CLIENTS     = 50
PSK_ITERATIONS  = 100,000
PSK_SALT        = "NCBP-v1-salt"
PSK_DKLEN       = 32 bytes
```

## Appendix B: Content Type Registry

| Value | MIME Type   | Description      | Status   |
|-------|------------|------------------|----------|
| 0x01  | text/plain | Plain UTF-8 text | Required |
| 0x02  | image/png  | PNG image        | Reserved |
| 0x03  | image/jpeg | JPEG image       | Reserved |
| 0x04  | text/html  | HTML rich text   | Reserved |
| 0x05  | text/uri-list | URI list      | Reserved |
| 0x06-0xFE | —     | —                | Reserved |
| 0xFF  | —          | Custom/Extension | Reserved |

## Appendix C: Example Message Exchange

```
Client A                    Server                     Client B
   |                          |                           |
   |--- [TLS Handshake] ---->|                           |
   |<-- [TLS Established] ---|                           |
   |                          |                           |
   |--- HELLO --------------->|                           |
   |<-- WELCOME --------------|                           |
   |                          |                           |
   |                          |<-- [TLS Handshake] ------|
   |                          |--- [TLS Established] --->|
   |                          |                           |
   |                          |<-- HELLO ----------------|
   |<-- PEER_JOIN ------------|--- WELCOME ------------->|
   |                          |                           |
   |--- CLIP ---------------->|                           |
   |                          |--- CLIP_NOTIFY --------->|
   |                          |                           |
   |                          |<-- CLIP -----------------|
   |<-- CLIP_NOTIFY ----------|                           |
   |                          |                           |
   |--- BYE ----------------->|                           |
   |                          |--- PEER_LEAVE ---------->|
   |                          |                           |
```

## Appendix D: Secret Send Exchange Example

```
Admin (Client A)                Server                     User (Client B)
     |                            |                              |
     |  [Both connected and       |                              |
     |   authenticated. B's       |                              |
     |   X25519 pubkey known      |                              |
     |   from PEER_JOIN]          |                              |
     |                            |                              |
     |--- SECURE_SEND ----------->|                              |
     |    to: B's Device ID       |                              |
     |    flags: REQUIRE_ACK      |   [Server reads target ID,   |
     |    ttl: 300 (5 min)        |    forwards blob unchanged]  |
     |    [encrypted blob]        |                              |
     |                            |--- SECURE_RECV ------------->|
     |                            |    from: A's Device ID       |
     |                            |    [same encrypted blob]     |
     |                            |                              |
     |                            |    [B derives shared secret  |
     |                            |     from A's ephemeral key,  |
     |                            |     decrypts with AES-GCM]   |
     |                            |                              |
     |                            |<-- SECURE_ACK ---------------|
     |<-- SECURE_ACK -------------|    status: READ (0x02)       |
     |    status: READ (0x02)     |                              |
     |                            |                              |
     | [A knows B received and    |                              |
     |  decrypted the secret]     |                              |
```

**What the server saw:** A sent an opaque 200-byte blob to B's Device ID.  
**What the server could NOT see:** The plaintext credentials inside.

## Appendix E: Secure Send Key Derivation Example

```
Sender (Admin):
  ephemeral_private = X25519_keygen()           → 32 random bytes
  ephemeral_public  = X25519_pubkey(ephemeral_private)

  shared = X25519(ephemeral_private, recipient_public_key)
  key    = HKDF-SHA256(shared, "NCBP-secret-send",
                       sender_id || recipient_id, 32)
  nonce  = random(12)

  ciphertext, tag = AES-256-GCM-Encrypt(key, nonce, plaintext)

Recipient (User):
  shared = X25519(my_private_key, ephemeral_public_from_message)
  key    = HKDF-SHA256(shared, "NCBP-secret-send",
                       sender_id || my_id, 32)

  plaintext = AES-256-GCM-Decrypt(key, nonce, ciphertext, tag)
```
