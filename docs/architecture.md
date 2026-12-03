# Architecture

This document describes the internal architecture of the Network ClipBoard Protocol (NCBP) system: how components are organized, how data flows between them, and how the implementation is structured across platforms.

---

## System Overview

NCBP uses a client-server relay model. A single server acts as a central relay for all connected clients on the local network. When any client copies text, it sends a CLIP message to the server, which broadcasts a CLIP_NOTIFY to every other connected client (or a targeted subset). Each receiving client writes the text to its local system clipboard.

![Architecture Overview](diagrams/architecture_overview.png)

All connections are point-to-point between each client and the server over TCP, wrapped in TLS 1.3. Clients never communicate with each other directly.

---

## Why Relay, Not Peer-to-Peer

A relay model was chosen over peer-to-peer for several reasons:

1. **Simplicity.** Each client maintains a single connection to the server rather than N connections to every other client. Adding or removing a device does not require reconfiguring every other device.

2. **NAT traversal.** On typical home and office networks, devices sit behind a router. A central server on the LAN is reachable by all clients without hole-punching or relay fallbacks.

3. **Access control.** The server is the single enforcement point for authentication. It can reject unauthorized clients, enforce targeted delivery, and control maximum client counts in one place.

4. **Peer awareness.** The server maintains the authoritative list of connected devices and pushes PEER_JOIN / PEER_LEAVE notifications. Clients do not need a consensus protocol for membership.

The server itself is stateless with respect to clipboard content -- it relays messages but does not persist them. If the server restarts, clients reconnect and resume syncing.

---

## Connection Lifecycle

Every client session follows this sequence:

```
Client                                  Server
  |                                       |
  |-------- TCP connect ----------------->|
  |<======= TLS 1.3 handshake ==========>|
  |                                       |
  |-------- HELLO (auth_hash, nonce) ---->|
  |                                       |  verify HMAC
  |<------- WELCOME (session_id, peers) --|
  |                                       |
  |         ... session active ...        |
  |                                       |
  |<------- PING -------------------------|  (every 30s)
  |-------- PONG ------------------------>|
  |                                       |
  |-------- BYE ------------------------->|
  |<------- (connection closed) ----------|
```

1. The client opens a TCP connection to the server (default port 31337).
2. A TLS 1.3 handshake establishes an encrypted channel.
3. The client sends a HELLO message containing its device name, a random nonce, and an HMAC-SHA256 computed over the nonce using the pre-shared key.
4. The server derives the same PSK from the shared passphrase, computes the expected HMAC, and compares using constant-time comparison. On success, it replies with WELCOME containing a session ID and the list of already-connected peers.
5. The server broadcasts a PEER_JOIN to all other clients.
6. The session is now active. CLIP and CLIP_NOTIFY messages flow as clipboard content changes.
7. The server sends PING every 30 seconds; the client replies with PONG. If no PONG arrives within 10 seconds, the server drops the connection.
8. Either side may send BYE for a graceful disconnect. The server broadcasts PEER_LEAVE to remaining clients.

---

## Message Flow Diagrams

### Authentication

![Authentication Sequence](diagrams/auth_sequence.png)

The sequence in detail:

1. Client generates a 16-byte random nonce
2. Client computes `auth_hash = HMAC-SHA256(PSK, nonce)`
3. Client sends HELLO with `device_id`, `name`, `nonce`, and `auth_hash`
4. Server derives PSK from same passphrase, computes expected HMAC
5. Server compares with `CRYPTO_memcmp()` (constant-time)
6. On match: WELCOME with `session_id` and current peer list
7. PEER_JOIN broadcast to all existing clients

### Clipboard Sync

![Clipboard Sync Flow](diagrams/clip_sync_flow.png)

The full clipboard synchronization pipeline, from detecting a copy on one device to pasting it on another. The SHA-256 content hash provides integrity verification independent of TLS (defense in depth). Target resolution at the server determines whether the clipboard is broadcast to all peers or routed to specific recipients.

### Targeted Send

![Targeted Send](diagrams/targeted_send.png)

When a CLIP includes a target list, the server enforces delivery to only those devices. Non-targeted peers never receive the data -- this is server-side enforcement, not client-side filtering. The filtered peer has no way to know the message even existed.

---

## Threading Model

![Threading Model](diagrams/threading_model.png)

### Server

The server uses a **thread-per-client** architecture with three levels of concurrency:

- **Recv thread**: runs a blocking read loop on the TLS connection. When a CLIP_NOTIFY arrives, it optionally filters by recv-from list, then either writes to the system clipboard (sync mode) or invokes the `on_clip` callback (GUI/mobile mode).
- **Clipboard thread**: in non-interactive mode, polls the system clipboard at 500ms intervals. It hashes the current content with SHA-256 and compares to the last-sent hash. If the content changed and was not set by an incoming clip, it sends a CLIP message. Skipped entirely in receive-only mode.
- **Main thread**: in interactive mode, reads user input and processes commands. In GUI mode, it runs the GTK event loop and communicates with the other threads via idle callbacks. In mobile mode, it runs the native UI event loop (Android Looper / iOS RunLoop).

---

## mDNS Discovery

![mDNS Discovery](diagrams/mdns_discovery.png)

NCBP implements mDNS service discovery from scratch using raw multicast UDP, with no dependency on Avahi or Bonjour.

### Service Registration

The server announces itself as `_ncbp._tcp.local.` on the multicast group `224.0.0.251:5353`. The announcement includes:

- **PTR record**: `_ncbp._tcp.local.` pointing to `<name>._ncbp._tcp.local.`
- **SRV record**: hostname and port
- **TXT record**: protocol version
- **A record**: server's IP address

Announcements are sent on startup and repeated every 60 seconds.

### Service Browsing

The client sends a PTR query for `_ncbp._tcp.local.` and listens for responses with a configurable timeout (default 3 seconds). It parses PTR, SRV, TXT, and A records from responses to build a list of discovered servers with their names, addresses, and ports.

### Implementation

The mDNS implementation handles DNS name encoding and decoding (label-length format with compression pointer support), multicast socket setup with `IP_ADD_MEMBERSHIP`, and response parsing. It operates entirely over UDP and does not require elevated privileges on most systems.

---

## Library Architecture

![Module Architecture](diagrams/module_architecture.png)

The core protocol implementation is built as a static library (`libncbp.a`) with a modular structure. Each module has a header in `include/ncbp/` and an implementation in `src/`.

| Module | Header | Responsibility |
|--------|--------|---------------|
| `protocol` | `protocol.h` | Header pack/unpack, timestamp generation, device ID generation |
| `message` | `message.h` | All 10 message type builders and parsers, targeted CLIP construction |
| `crypto` | `crypto.h` | PSK derivation (PBKDF2), HMAC-SHA256, SHA-256, TLS contexts, X509 cert generation |
| `io` | `io.h` | Connection abstraction (plain TCP or TLS), message framing over stream |
| `server` | `server.h` | Accept loop, client slot management, broadcast, targeted routing |
| `client` | `client.h` | Connection, recv/clipboard threads, interactive commands, peer tracking |
| `clipboard` | `clipboard.h` | Platform-specific clipboard read/write (xclip, xsel, wl-clipboard, pbcopy) |
| `discovery` | `discovery.h` | mDNS announcer and browser (raw multicast UDP), DNS record encoding |
| `log` | `log.h` | Timestamped logging with configurable levels |

The master include `ncbp/ncbp.h` pulls in all module headers.

---

## Platform Binaries

![Platform Support](diagrams/platform_support.png)

The NCBP codebase produces binaries for multiple platforms, all sharing the same C core:

| Platform | Binary | UI Framework | Build System |
|----------|--------|-------------|-------------|
| Linux / macOS (CLI) | `ncbp-server`, `ncbp-client` | Terminal (stdin/stdout) | CMake |
| Linux (Desktop) | `ncbp-server-gui`, `ncbp-client-gui` | GTK 3 | CMake + pkg-config |
| Android | APK | Jetpack Compose (Kotlin) | Gradle + NDK CMake |
| iOS | App | SwiftUI (Swift) | Xcode |

All platform binaries link against the same `libncbp` core. The GUI and mobile applications use callbacks (`on_clip`, `on_peer`) instead of the interactive stdin loop, and run the network threads alongside the platform's native event loop.

---

## Data Flow Summary

1. User copies text on Device A.
2. Client A's clipboard thread detects the change (SHA-256 hash comparison).
3. Client A builds a CLIP message (content + hash + optional targets) and sends it over TLS.
4. Server receives the CLIP, parses any target list, and broadcasts CLIP_NOTIFY to matching clients.
5. Client B's recv thread receives CLIP_NOTIFY, checks recv-from filters, and writes to the local clipboard.
6. User pastes on Device B -- the text from Device A is there.

The entire path from copy to paste typically completes in under 50 milliseconds on a local network.
