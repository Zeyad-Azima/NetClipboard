# Configuration Reference

NCBP is configured through command-line flags and compile-time constants. There are no configuration files. All settings are either passed on the command line at runtime or defined in the protocol header at compile time.

---

## Server Configuration

| Parameter | Flag | Default | Description |
|-----------|------|---------|-------------|
| Passphrase | `-k`, `--key` | `netclipboard` | Shared secret for client authentication. The passphrase is processed through PBKDF2-HMAC-SHA256 to derive a 32-byte PSK. |
| Port | `-p`, `--port` | `31337` | TCP port the server listens on. |
| Bind address | `--host` | `0.0.0.0` | Network interface to bind. `0.0.0.0` listens on all interfaces. Use a specific IP to restrict access. |
| Server name | `-n`, `--name` | `NCBP-Server` | Name used in mDNS service announcements and log output. |
| TLS | (enabled by default) | on | TLS 1.3 encryption. Disable with `--no-tls` for testing. |
| mDNS | (enabled by default) | on | DNS-SD service announcement on the local network. Disable with `--no-mdns`. |
| Verbose | `-v`, `--verbose` | off | Print detailed protocol and connection debug output to stderr. |

---

## Client Configuration

| Parameter | Flag | Default | Description |
|-----------|------|---------|-------------|
| Server host | (positional argument) | `127.0.0.1` | IP address or hostname of the NCBP server. |
| Passphrase | `-k`, `--key` | `netclipboard` | Must match the server's passphrase. |
| Port | `-p`, `--port` | `31337` | Server port to connect to. |
| Device name | `-n`, `--name` | system hostname | The name shown to other peers. |
| Interactive | `-i`, `--interactive` | off | Enable interactive mode (typed text is sent as clipboard content). |
| TLS | (enabled by default) | on | Disable with `--no-tls`. Must match the server's TLS setting. |
| mDNS discovery | `--discover` | off | Auto-discover a server via mDNS instead of specifying a host. |
| Mode | `--mode` | `both` | Operating mode: `both`, `send`, or `recv`. |
| Send-to filter | `--send-to` | (all peers) | Comma-separated peer names. Only these peers receive your clips. |
| Recv-from filter | `--recv-from` | (all peers) | Comma-separated peer names. Only clips from these peers are accepted. |
| Verbose | `-v`, `--verbose` | off | Detailed debug output. |

---

## TLS Configuration

### Certificate Generation

When TLS is enabled (the default), the server generates a self-signed X509 certificate and 2048-bit RSA private key in memory at startup. No files are read from or written to disk. The certificate is:

- Valid for 365 days from server start
- Uses the subject `CN=NCBP-Server`
- Created using OpenSSL's programmatic API (no shell-out to the `openssl` command)

### Custom Certificates

The server accepts custom certificate and key file paths via the `ncbp_server_init()` API. This is not currently exposed through the CLI but can be added by passing file paths in `cmd/ncbp_server.c`. When custom paths are provided, the server loads those files instead of generating a self-signed certificate.

### Cipher Suite

NCBP uses TLS 1.3 exclusively. The effective cipher suite is `TLS_AES_256_GCM_SHA384`, negotiated by OpenSSL. Older TLS versions (1.2 and below) are not accepted.

### Client Certificate Verification

The server does not request or verify client certificates. Authentication is performed at the application layer via HMAC-SHA256 challenge-response in the HELLO/WELCOME exchange.

---

## mDNS Configuration

### Service Type

NCBP uses the DNS-SD service type `_ncbp._tcp.local.` for service discovery.

### Announcement

The server sends mDNS announcements on startup and every 60 seconds thereafter. Each announcement includes:

| Record Type | Content |
|-------------|---------|
| PTR | `_ncbp._tcp.local.` pointing to the server's service name |
| SRV | Port number and hostname |
| TXT | Protocol version, server name |
| A | Server's IPv4 address |

### Discovery

The client's `--discover` flag sends a PTR query for `_ncbp._tcp.local.` to the multicast address 224.0.0.251:5353. It waits for responses using `poll()` with a timeout. The first responding server is used.

### Multicast Address

mDNS uses the standard multicast group:
- IPv4: `224.0.0.251`
- Port: `5353`
- TTL: `255` (link-local)

---

## Protocol Constants

These values are defined in `include/ncbp/protocol.h` and are fixed at compile time. Changing any of them requires rebuilding all binaries. All clients and the server in a deployment must use the same values.

| Constant | Value | Description |
|----------|-------|-------------|
| `NCBP_MAGIC` | `0x4E42` | Protocol magic bytes ("NB" in ASCII). Present in every message header. |
| `NCBP_VERSION` | `0x01` | Protocol version. |
| `NCBP_HEADER_SIZE` | `36` | Fixed header size in bytes. |
| `NCBP_MAX_PAYLOAD` | `1048576` (1 MiB) | Maximum payload size per message. Messages exceeding this are rejected. |
| `NCBP_MAX_DEVICE_NAME` | `255` | Maximum length of a device name in bytes. |
| `NCBP_DEFAULT_PORT` | `31337` | Default TCP port. |
| `NCBP_PING_INTERVAL` | `30` | Seconds between keepalive PING messages. |
| `NCBP_PONG_TIMEOUT` | `10` | Seconds to wait for a PONG response before considering the connection dead. |
| `NCBP_HELLO_TIMEOUT` | `5` | Seconds to wait for a HELLO message after a client connects. |
| `NCBP_BYE_TIMEOUT` | `5` | Seconds to wait for a BYE acknowledgment during graceful disconnect. |
| `NCBP_MAX_CLIENTS` | `50` | Maximum concurrent authenticated client connections. |
| `NCBP_PSK_ITERATIONS` | `100000` | PBKDF2 iteration count for PSK derivation. |
| `NCBP_PSK_DKLEN` | `32` | Derived key length in bytes (256 bits). |
| `NCBP_DEVICE_ID_LEN` | `16` | Device identifier length in bytes (128 bits, randomly generated). |
| `NCBP_HASH_LEN` | `32` | SHA-256 hash length used for content integrity and authentication. |
| `NCBP_NONCE_LEN` | `16` | Nonce length used in HELLO authentication. |
| `NCBP_PING_DATA_LEN` | `8` | Payload size of PING/PONG messages. |
| `NCBP_PSK_SALT` | `"NCBP-v1-salt"` | Fixed salt for PBKDF2 key derivation. |
| `NCBP_PSK_SALT_LEN` | `11` | Length of the salt string. |

---

## Compile-Time vs Runtime Configuration

### Compile-time only

The following can only be changed by editing source code and rebuilding:

- Protocol constants (magic, version, header size, max payload)
- PSK parameters (salt, iteration count, key length)
- Maximum client count
- Keepalive timing
- mDNS service type and multicast address

### Runtime (command-line)

The following are set per invocation:

- Passphrase
- Port and bind address
- Device name
- TLS on/off
- mDNS on/off
- Operating mode (send/recv/both)
- Send-to and recv-from filters
- Verbose logging

### Runtime (interactive commands)

While a client is connected, these can be changed without reconnecting:

- Send-to filter (`/send-to`)
- Recv-from filter (`/recv-from`)

The operating mode is set at startup and cannot be changed at runtime in the CLI client. In the GUI clients (desktop and mobile), the mode can be changed while connected.

---

## Clipboard Backend Selection

NCBP auto-detects the system clipboard tool at runtime. It tries each backend in order until one succeeds:

### Linux

| Priority | Read Command | Write Command | Environment |
|----------|-------------|---------------|-------------|
| 1 | `wl-paste` | `wl-copy` | Wayland (`$WAYLAND_DISPLAY` set) |
| 2 | `xclip -selection clipboard -o` | `xclip -selection clipboard` | X11 |
| 3 | `xsel --clipboard --output` | `xsel --clipboard --input` | X11 |

### macOS

| Read Command | Write Command |
|-------------|---------------|
| `pbpaste` | `pbcopy` |

### Selection

The selection is automatic based on what tools are installed and what display server is active. There is no configuration flag to override the clipboard backend. If you need a specific backend, ensure only that tool is installed, or modify `src/clipboard.c`.

### Mobile

The Android and iOS apps do not use system clipboard backends. Text is entered manually through the app's UI and sent via the NCBP protocol. Received text is displayed in the app's clipboard history panel.
