# NCBP Roadmap & Future Plans

**Version:** 1.0 → 2.0+  
**Last Updated:** November 2026

---

## Current State (v1.0)

- [x] RFC specification (full wire format, state machines, IANA section)
- [x] Pure C implementation (libncbp.a + server + client binaries)
- [x] TLS 1.3 mandatory encryption (AES-256-GCM)
- [x] PSK authentication (PBKDF2-HMAC-SHA256, 100K iterations)
- [x] SHA-256 content integrity on every CLIP
- [x] mDNS/DNS-SD service discovery (raw multicast, no Avahi)
- [x] Thread-per-client server architecture
- [x] Cross-platform clipboard (Linux xclip/xsel/wl-clipboard, macOS pbcopy/pbpaste)
- [x] 22 unit + integration tests
- [x] CMake build system

---

## Phase 1: Security Hardening

**Priority:** Critical  
**Goal:** Make NCBP deployable on real networks, not just demos.

### 1.1 Auth Rate Limiter

- Track failed auth attempts per source IP
- After 3 failures within 60 seconds → block IP for 60 seconds
- Log blocked attempts at WARN level
- Configurable: `--auth-ban-time 60` and `--auth-max-attempts 3`

### 1.2 Connection Throttling

- Max 3 concurrent connections per IP (configurable `--max-per-ip`)
- Max 50 total clients (already in spec, enforce in code)
- Send `ERROR(SERVER_FULL)` when at capacity

### 1.3 Timeout Enforcement

| Timeout | Value | Current Status |
|---------|-------|----------------|
| HELLO timeout | 5s after TCP connect | **Not enforced** |
| PONG timeout | 10s after PING sent | **Not enforced** |
| BYE timeout | 5s after BYE sent | **Not enforced** |

All three must be enforced — a client that doesn't complete handshake
in 5s gets disconnected.

### 1.4 Clipboard Memory Security

- Auto-clear clipboard content from server memory after forwarding
- Optional client-side TTL: `--clip-ttl 30` clears received clip from
  local clipboard after 30 seconds
- Explicit `memset` / `OPENSSL_cleanse` on sensitive buffers before free
- Never swap sensitive data to disk (mlock on PSK and content buffers)

### 1.5 Client Allow-List (optional)

- `--allow-list /path/to/allowed_devices.txt`
- File contains one Device ID (UUID) per line
- Server rejects HELLO from unknown Device IDs even with valid PSK
- Useful for high-security environments

---

## Phase 2: Protocol Completeness

**Priority:** High  
**Goal:** Implement everything the RFC specifies but the code doesn't do yet.

### 2.1 Server PING Timer

- Server sends PING to every client every 30 seconds
- If no PONG within 10 seconds → disconnect client, broadcast PEER_LEAVE
- Use a dedicated keepalive thread or per-client timer

### 2.2 Client Auto-Reconnect

- On unexpected disconnect, client retries with exponential backoff
- Schedule: 1s → 2s → 4s → 8s → 16s → 30s (cap)
- Display reconnection attempts to user
- Re-authenticate on reconnect (new HELLO/WELCOME)

### 2.3 Message ID Sequencing

- Currently hardcoded to 0
- Implement a per-connection wrapping uint16 counter
- Useful for future ACK support and message deduplication

### 2.4 Proper Error Responses

- `SERVER_FULL` (0x0005) when at max clients
- `VERSION_MISMATCH` (0x0002) when client sends wrong version
- `PAYLOAD_TOO_LARGE` (0x0003) when clip exceeds 1 MiB
- `INVALID_MESSAGE` (0x0004) for malformed packets

---

## Phase 3: Secret Send (Secure Direct Messages)

**Priority:** High  
**Goal:** Allow one client to send sensitive data (credentials, API keys,
secrets) to a specific target client through the server, end-to-end
encrypted so the server cannot read the content.

### 3.1 Concept

```
Admin (Client A)                    Server                      User (Client B)
     |                                |                              |
     |  1. Know B's public key        |                              |
     |     (from PEER_JOIN)           |                              |
     |                                |                              |
     |  2. Encrypt payload with       |                              |
     |     shared secret (X25519)     |                              |
     |                                |                              |
     |--- SECURE_SEND(to=B) -------->|                              |
     |    [encrypted blob]            |                              |
     |                                |--- SECURE_RECV ------------>|
     |                                |    [same encrypted blob]     |
     |                                |                              |
     |                                |    3. Decrypt with shared    |
     |                                |       secret (X25519)        |
     |                                |                              |
     |                                |<-- SECURE_ACK --------------|
     |<-- SECURE_ACK -----------------|    [read receipt]            |
     |                                |                              |
     |  4. Sender knows it was read   |                              |
```

**Key properties:**
- **Routed, not broadcast**: Server forwards to exactly one target Device ID
- **E2E encrypted**: Server sees only an opaque ciphertext blob — cannot decrypt
- **Ephemeral keys**: X25519 key exchange per session, keys rotate on reconnect
- **Read receipts**: Sender gets confirmation when recipient decrypts
- **Auto-expire**: Undelivered secrets expire after configurable timeout
- **Burn after reading**: Optional flag — recipient can only decrypt once

### 3.2 Key Exchange

Each client generates an X25519 keypair on connect. The public key is
included in the HELLO message and distributed to peers via PEER_JOIN
and WELCOME.

```
PEER_JOIN payload (extended):
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
| Device ID (16 bytes)                                          |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
| Device Name Length (2 bytes)  | Device Name (UTF-8) ...       |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
| X25519 Public Key (32 bytes)                                  |
|                                                               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

Shared secret derivation:
```
shared_secret = X25519(my_private_key, peer_public_key)
encryption_key = HKDF-SHA256(shared_secret, salt="NCBP-secret-send", info=sender_id||receiver_id, dklen=32)
```

### 3.3 New Message Types

| Value | Name         | Direction       | Description                    |
|-------|--------------|-----------------|--------------------------------|
| 0x0B  | SECURE_SEND  | Client → Server | E2E encrypted direct message   |
| 0x0C  | SECURE_RECV  | Server → Client | Forwarded encrypted message    |
| 0x0D  | SECURE_ACK   | Bidirectional   | Read receipt / delivery confirm|

### 3.4 SECURE_SEND Payload (0x0B)

```
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
| Target Device ID (16 bytes)                                   |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
| Flags (1 byte)   | TTL seconds (4 bytes)                     |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
| Ephemeral Public Key (32 bytes) — sender's per-message key    |
|                                                               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
| Nonce (12 bytes)              |                               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
| Ciphertext Length (4 bytes)                                   |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
| Ciphertext (AES-256-GCM encrypted) ...                       |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
| Auth Tag (16 bytes) — GCM authentication tag                  |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

**Flags byte:**
```
Bit 0: BURN_AFTER_READ  — recipient can decrypt once, then key is wiped
Bit 1: REQUIRE_ACK      — sender expects SECURE_ACK back
Bit 2: HIGH_SENSITIVITY — recipient should not paste to clipboard, display only
Bit 3-7: Reserved
```

**What the server sees:** Target Device ID + opaque encrypted blob.  
**What the server does:** Look up target, forward as SECURE_RECV, or queue if offline.  
**What the server CANNOT do:** Read the plaintext.

### 3.5 SECURE_ACK Payload (0x0D)

```
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
| Original Sender Device ID (16 bytes)                          |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
| Original Message ID (2 bytes) | Status (1 byte)              |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

**Status values:**
```
0x01 = DELIVERED  — server confirms target is connected
0x02 = READ       — recipient decrypted the message
0x03 = EXPIRED    — TTL elapsed before delivery
0x04 = REJECTED   — recipient declined
```

### 3.6 Client UX for Secret Send

**Interactive mode commands:**
```
/secret @DeviceName          → start composing a secret to that peer
/secret @DeviceName "the actual secret text"  → one-shot send
/secret @DeviceName --burn   → burn after reading
/secret @DeviceName --ttl 60 → expire after 60 seconds
/secrets                     → list pending/sent secrets with delivery status
```

**Programmatic API:**
```c
int ncbp_client_send_secret(ncbp_client_t *c,
                           const uint8_t target_device_id[16],
                           const char *plaintext,
                           uint32_t ttl_seconds,
                           uint8_t flags);
```

### 3.7 Security Properties

| Property | Mechanism |
|---|---|
| Server can't read secrets | X25519 + AES-256-GCM E2E encryption |
| Forward secrecy | Ephemeral key per message |
| Recipient authenticity | Public key bound to Device ID in authenticated session |
| Tamper detection | GCM auth tag verification |
| Replay protection | Unique nonce per message + message ID |
| Burn after read | Recipient wipes key material after first decrypt |
| Expiry | Server drops queued messages after TTL |

---

## Phase 4: Testing & Quality

**Priority:** High  
**Goal:** Prove the implementation is correct and safe.

### 4.1 TLS End-to-End Test

- Server with auto-generated certs + client with TLS
- Full HELLO → WELCOME → CLIP → CLIP_NOTIFY cycle over TLS
- Verify cert generation, SSL_accept, SSL_connect all work

### 4.2 Memory Safety

- Full Valgrind pass: zero leaks, zero invalid reads/writes
- Build with `-fsanitize=address,undefined` (ASan + UBSan)
- CI pipeline that runs tests under sanitizers

### 4.3 Fuzz Testing

- AFL++ or libFuzzer on `ncbp_header_unpack()`
- Fuzz `ncbp_parse_hello()`, `ncbp_parse_clip()`, all parsers
- Fuzz the full `ncbp_conn_read_msg()` with random byte streams
- Goal: zero crashes on arbitrary input

### 4.4 Stress Testing

- 50 concurrent clients (the max)
- 51st client gets SERVER_FULL error
- Rapid connect/disconnect cycling
- Large clipboard (1 MiB) broadcast to all 50 peers
- Measure latency: target sub-100ms on LAN

### 4.5 mDNS Test

- Server announces, client discovers on loopback
- Verify PTR/SRV/TXT/A records parse correctly
- Multiple servers on network — client lists all

---

## Phase 5: Production Readiness

**Priority:** Medium  
**Goal:** Make NCBP installable and runnable as a system service.

### 5.1 Config File

```ini
# /etc/ncbp/server.conf
[server]
host = 0.0.0.0
port = 31337
passphrase = my-secret-phrase
max_clients = 50
max_per_ip = 3

[tls]
enabled = true
cert = /etc/ncbp/certs/server.crt
key = /etc/ncbp/certs/server.key

[mdns]
enabled = true
name = Office-NCBP

[security]
auth_max_attempts = 3
auth_ban_seconds = 60
clip_ttl = 0
allow_list =

[logging]
level = info
file = /var/log/ncbp/server.log
```

### 5.2 Daemonization

- `--daemon` flag: fork, setsid, redirect stdio to /dev/null
- PID file: `/var/run/ncbp-server.pid`
- systemd service unit:

```ini
[Unit]
Description=NCBP Network Clipboard Server
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
ExecStart=/usr/bin/ncbp-server --config /etc/ncbp/server.conf
Restart=on-failure
RestartSec=5
User=ncbp
Group=ncbp
NoNewPrivileges=true
ProtectSystem=strict
ProtectHome=true
ReadWritePaths=/var/log/ncbp /var/run

[Install]
WantedBy=multi-user.target
```

### 5.3 Man Pages

- `ncbp-server(1)` — server binary usage, all options, config file format
- `ncbp-client(1)` — client binary usage, interactive commands, discovery
- `ncbp(7)` — protocol overview, security model, architecture

### 5.4 Packaging

- **Debian/Ubuntu**: `.deb` package with postinst (create ncbp user, generate certs)
- **Red Hat/Fedora**: `.rpm` spec file
- **Arch**: PKGBUILD for AUR
- **macOS**: Homebrew formula
- **Docker**: Alpine-based image, `docker run ncbp-server -k "secret"`

### 5.5 Logging

- Log to file with rotation (reopen on SIGHUP)
- JSON log format option for structured logging: `--log-format json`
- Separate auth log for security audit trail

---

## Phase 6: RFC Submission

**Priority:** Medium  
**Goal:** Get NCBP published as an Internet-Draft, path to formal RFC.

### 6.1 Format Conversion

- Convert `RFC_NCBP.md` → `xml2rfc` XML (RFC 7991 format)
- Document name: `draft-netclipboard-ncbp-00`
- Add IETF boilerplate, IPR statements, author info
- Generate plain-text and HTML outputs

### 6.2 Submission

- Submit to IETF Datatracker (https://datatracker.ietf.org/submit/)
- Publish as Experimental/Independent Submission
- Gets a permanent public URL

### 6.3 Community Review

- Post to relevant IETF mailing lists
- Collect feedback, publish revisions (-01, -02, etc.)
- Consider Working Group adoption if there's interest

---

## Phase 7: Protocol v2 Features

**Priority:** Future  
**Goal:** Extend NCBP beyond text-only clipboard sync.

### 7.1 Rich Content Types

Already reserved in RFC Appendix B:

| Type | Content | Implementation |
|------|---------|----------------|
| 0x02 | image/png | PNG clipboard (screenshots) |
| 0x03 | image/jpeg | Photo clipboard |
| 0x04 | text/html | Rich text with formatting |
| 0x05 | text/uri-list | Shared links / file URIs |

- Chunked transfer for large content (images)
- Content-type negotiation: clients advertise supported types
- Thumbnail preview in CLIP_NOTIFY, full content on request

### 7.2 Clipboard History

- Server maintains a ring buffer of last N clips (configurable, default 50)
- New message: `HISTORY_REQ` (0x0F) — client requests missed clips
- New message: `HISTORY_RSP` (0x10) — server sends clip batch
- Useful when a device reconnects after being offline
- Optional persistent storage (SQLite) for server-side history

### 7.3 Clipboard Channels

- Multiple named clipboard "rooms" on one server
- Clients subscribe to channels: `/join #design`, `/join #dev`
- CLIP messages carry a channel ID
- Use case: different teams share different clipboards
- Default channel `#general` for backwards compatibility

### 7.4 End-to-End Encryption (Full)

- Extend Secret Send's X25519 mechanism to ALL messages
- Server becomes a pure relay — zero knowledge of any content
- Group key agreement for broadcast (MLS-like protocol)
- Key rotation on peer join/leave

### 7.5 WAN Mode

- NAT traversal via STUN/TURN
- Optional relay server on the internet
- Same protocol, same encryption, works across networks
- Requires user accounts or invite tokens (PSK alone isn't enough)

### 7.6 File Transfer

- New content type for arbitrary files
- Chunked transfer with progress reporting
- Resume interrupted transfers
- Size limit: configurable, default 100 MiB
- Use case: "copy a file on laptop, paste on desktop"

### 7.7 Mobile & Desktop Clients

| Platform | Clipboard API | Status |
|----------|--------------|--------|
| Linux (X11) | xclip / xsel | Done (shell-out) |
| Linux (Wayland) | wl-copy / wl-paste | Done (shell-out) |
| macOS | pbcopy / pbpaste | Done (shell-out) |
| Windows | Win32 OpenClipboard/SetClipboardData | Planned |
| Android | ClipboardManager API | Planned |
| iOS | UIPasteboard | Planned |
| Linux (native) | X11 Selections API (libX11) | Planned (replace shell-out) |
| macOS (native) | NSPasteboard (Objective-C) | Planned (replace shell-out) |

Native clipboard access removes the dependency on external tools and
enables event-driven clipboard monitoring instead of polling.

### 7.8 Web Interface

- Lightweight HTTP status page on the server (optional)
- Shows: connected peers, clip count, uptime, version
- WebSocket bridge: browser can join as an NCBP client
- Use case: paste from phone browser to desktop

### 7.9 Access Control & Roles

| Role | Can Broadcast | Can Secret Send | Can Receive | Can Admin |
|------|:---:|:---:|:---:|:---:|
| Admin | Yes | Yes | Yes | Yes |
| User | Yes | Yes | Yes | No |
| Viewer | No | No | Yes | No |
| Sender | Yes | Yes | No | No |

- Server-side role assignment by Device ID
- Admin can kick peers, change settings at runtime
- New messages: `ADMIN_CMD` (0x11), `ADMIN_RSP` (0x12)
- Admin commands: `/kick @device`, `/ban @device`, `/roles`, `/stats`

### 7.10 Audit Log

- Server records: who sent what (hash only, not content), when, to whom
- Secret Send: log that a secret was sent from A to B (not the content)
- Exportable as JSON for compliance
- Configurable retention period
- Use case: enterprise compliance — "prove that credentials were shared
  through the approved channel, not email"

---

## Phase 8: Ecosystem

**Priority:** Long-term

### 8.1 Protocol Compliance Test Suite

- Standalone test tool: `ncbp-conformance`
- Tests any NCBP implementation against the RFC
- Wire-level validation: "does this server respond correctly to X?"
- Useful for third-party implementations

### 8.2 Client Libraries

- `libncbp` (C) — already exists
- `ncbp-go` — Go bindings
- `ncbp-rs` — Rust bindings
- `ncp-py` — Python bindings (ctypes wrapper around libncbp)
- `ncbp-js` — Node.js / Electron for desktop apps

### 8.3 Integrations

- **tmux plugin**: sync clipboard across tmux sessions on remote machines
- **SSH forwarding**: tunnel NCBP over SSH for remote clipboard sync
- **IDE plugins**: VS Code, JetBrains — share code snippets between team editors
- **CI/CD**: pipe build artifacts or deployment URLs to team clipboards

---

## Implementation Priority Summary

```
NOW        Phase 1: Security Hardening
           Phase 2: Protocol Completeness
           Phase 3: Secret Send ★
           Phase 4: Testing & Quality

NEXT       Phase 5: Production Readiness
           Phase 6: RFC Submission

LATER      Phase 7: Protocol v2 Features
           Phase 8: Ecosystem
```

---

## Version Mapping

| Version | Milestone |
|---------|-----------|
| v1.0 | Current — text clipboard sync, PSK, TLS, mDNS |
| v1.1 | Security hardening + protocol completeness |
| v1.2 | Secret Send + E2E encryption |
| v1.3 | Production packaging + config file + systemd |
| v2.0 | Rich content (images, files) + clipboard history |
| v2.1 | Channels + roles + access control |
| v3.0 | WAN mode + mobile clients + web interface |
