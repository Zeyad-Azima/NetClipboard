# NCBP Server Guide

The NCBP server acts as a relay between connected clients. When one client copies text, the server receives it and broadcasts it to all other authenticated clients on the network. The server handles authentication, peer tracking, and message routing.

![Threading Model](diagrams/threading_model.png)

---

## Starting the Server

The simplest way to start a server:

```bash
./ncbp-server -k "my-secret-passphrase"
```

This binds to `0.0.0.0:31337` with TLS enabled, auto-generates a self-signed certificate, announces via mDNS, and waits for client connections.

### Common Startup Examples

```bash
# Minimal — TLS on, mDNS on, default port
./ncbp-server -k "my-secret-passphrase"

# Custom port and server name
./ncbp-server -p 9000 -n "OfficeRelay" -k "strongpass"

# Bind to a specific interface
./ncbp-server --host 192.168.1.10 -k "strongpass"

# Disable TLS (testing only — traffic is unencrypted)
./ncbp-server --no-tls -k "strongpass"

# Disable mDNS service announcement
./ncbp-server --no-mdns -k "strongpass"

# Verbose logging (debug-level output)
./ncbp-server -k "strongpass" -v
```

---

## TLS Encryption

By default, the server requires TLS 1.3 for all connections. This encrypts every byte on the wire with AES-256-GCM.

### Auto-Generated Certificates

When no certificate paths are provided, the server generates a self-signed X.509 certificate and RSA-2048 private key in memory at startup. These are ephemeral — they exist only for the lifetime of the process.

Clients connecting with `--no-tls` will be rejected by a TLS-enabled server, and vice versa. Both sides must agree on whether TLS is active.

### Custom Certificates

If you have your own certificate (e.g., from an internal CA), pass them at startup:

```bash
./ncbp-server -k "strongpass" --cert /path/to/server.crt --key /path/to/server.key
```

This is useful in environments where clients validate the server certificate against a trusted CA.

### Disabling TLS

For local testing or debugging, TLS can be disabled:

```bash
./ncbp-server --no-tls -k "strongpass"
```

All clients must also connect with `--no-tls`. Do not run without TLS on untrusted networks — clipboard contents (which may include passwords, tokens, or sensitive text) would be transmitted in cleartext.

---

## Authentication

NCBP uses Pre-Shared Key (PSK) authentication. Every server and client must share the same passphrase.

### How It Works

1. The passphrase is never sent over the wire.
2. Both sides derive a 256-bit key from the passphrase using **PBKDF2-HMAC-SHA256** with 100,000 iterations and the salt `NCBP-v1-salt`.
3. During the HELLO handshake, the client sends `HMAC-SHA256(PSK, random_nonce)` to prove it knows the key.
4. The server independently computes the same HMAC and compares using constant-time comparison (`CRYPTO_memcmp`) to prevent timing attacks.
5. If the HMAC matches, the server responds with WELCOME and the current peer list. If not, the server sends an ERROR and drops the connection.

### Choosing a Strong Passphrase

- Use at least 16 characters.
- Mix uppercase, lowercase, numbers, and symbols.
- Do not reuse a passphrase from another service.
- All clients connecting to this server must use the exact same passphrase.

The 100,000 PBKDF2 iterations add significant cost to brute-force attacks. Even so, a weak passphrase like `password` or `1234` can still be guessed.

---

## mDNS Service Discovery

The server announces itself on the local network using mDNS (multicast DNS), following the DNS-SD standard. This allows clients to find the server automatically without knowing its IP address.

### How It Works

- The server sends DNS records to the multicast group `224.0.0.251:5353`.
- It advertises the service type `_ncbp._tcp.local.` with PTR, SRV, TXT, and A records.
- The TXT record includes the server name.
- Announcements are sent at startup and repeated every 60 seconds.

Clients can discover the server with:

```bash
./ncbp-client --discover -k "strongpass"
```

### Disabling mDNS

If you do not want the server to be discoverable:

```bash
./ncbp-server --no-mdns -k "strongpass"
```

Clients must then connect by IP address directly.

---

## Monitoring

### Log Output

The server logs all significant events to stderr:

- Client connections and disconnections
- Authentication successes and failures
- Clipboard messages relayed (sender, size, target count)
- Peer join and leave notifications
- Errors and protocol violations

Enable verbose (debug-level) logging with `-v`:

```bash
./ncbp-server -k "strongpass" -v
```

### Connected Clients

The server tracks all active clients internally. Each client slot stores:

- Device ID (16-byte random identifier)
- Device name (human-readable, set by the client)
- Session ID (assigned by the server at authentication)
- Connection state (active, authenticated)

The server GUI (`ncbp-server-gui`) provides a live table of connected devices. In the CLI server, client activity is visible through log messages.

---

## Running as a Service

For production or always-on deployments, run the server as a systemd service.

### systemd Unit File

Create `/etc/systemd/system/ncbp-server.service`:

```ini
[Unit]
Description=NCBP Network Clipboard Server
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
ExecStart=/usr/local/bin/ncbp-server -k "your-passphrase-here" -n "Office"
Restart=on-failure
RestartSec=5
User=ncbp
Group=ncbp
NoNewPrivileges=yes
ProtectSystem=strict
ProtectHome=yes

[Install]
WantedBy=multi-user.target
```

Then enable and start:

```bash
sudo systemctl daemon-reload
sudo systemctl enable ncbp-server
sudo systemctl start ncbp-server
sudo systemctl status ncbp-server
```

### Notes

- Create a dedicated `ncp` user: `sudo useradd -r -s /usr/sbin/nologin ncbp`
- The passphrase is visible in the process list. For better security, consider reading it from an environment variable or a file with restricted permissions.
- Logs go to the journal: `journalctl -u ncbp-server -f`

---

## Performance

### Thread Model

The server uses a **thread-per-client** architecture. Each authenticated client gets its own POSIX thread (`pthread`) for reading messages. A shared mutex (`clients_lock`) protects the client list during broadcasts and peer list updates.

### Limits

| Parameter       | Value    | Notes                                      |
|-----------------|----------|--------------------------------------------|
| Max clients     | 50       | Compile-time constant `NCBP_MAX_CLIENTS`    |
| Max payload     | 1 MiB    | Per-message limit for clipboard content    |
| Ping interval   | 30s      | Keepalive sent every 30 seconds            |
| Pong timeout    | 10s      | Client dropped if no pong within 10s       |
| Hello timeout   | 5s       | Unauthenticated connection dropped after 5s|

### Resource Usage

- Memory: each client slot is small (device ID, name, connection state, SSL structures). OpenSSL per-connection state is the largest component.
- CPU: negligible at idle. PBKDF2 derivation during client authentication is the most expensive operation (100K iterations, once per connection).
- Network: minimal overhead. The 36-byte NCBP header is compact, and messages are only sent when clipboard content changes.

---

## CLI Reference

| Flag / Option      | Short | Default       | Description                            |
|--------------------|-------|---------------|----------------------------------------|
| `--key`            | `-k`  | (required)    | Shared passphrase for PSK auth         |
| `--port`           | `-p`  | `31337`       | TCP port to listen on                  |
| `--host`           |       | `0.0.0.0`     | Bind address                           |
| `--name`           | `-n`  | hostname      | Server name (shown in mDNS and logs)   |
| `--no-tls`         |       | TLS on        | Disable TLS encryption                 |
| `--no-mdns`        |       | mDNS on       | Disable mDNS service announcement      |
| `--cert`           |       | auto-generate | Path to TLS certificate file           |
| `--key-file`       |       | auto-generate | Path to TLS private key file           |
| `--verbose`        | `-v`  | off           | Enable debug-level logging             |
| `--help`           | `-h`  |               | Show usage and exit                    |
