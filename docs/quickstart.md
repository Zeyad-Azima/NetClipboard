# Quick Start

Get two machines sharing clipboards in under five minutes.

![Architecture Overview](diagrams/architecture_overview.png)

---

## 1. Build

```bash
cd NetClipboard
mkdir build && cd build
cmake ..
make -j$(nproc)
```

You should see `Results: 22/22 passed` if you run `./ncbp-tests`.

---

## 2. Start the Server

On the machine that will act as the relay:

```bash
./ncbp-server -k "my-secret-passphrase"
```

Output:

```
[INFO] TLS certificate generated
[INFO] Server listening on 0.0.0.0:31337 (TLS)
[INFO] mDNS announced: NCBP-Server._ncbp._tcp.local.
```

The server is now waiting for client connections. It listens on port 31337 by default, with TLS enabled and mDNS service announcement active.

---

## 3. Connect a Client

Open a second terminal (on the same machine or another machine on the same network) and connect:

```bash
./ncbp-client 192.168.1.100 -k "my-secret-passphrase"
```

Replace `192.168.1.100` with the server's IP address. For testing on the same machine, use `127.0.0.1`.

Output:

```
[INFO] Connected to 127.0.0.1:31337 (TLS)
[INFO] Authenticated. Session #1
[INFO] Monitoring clipboard...
```

The client is now monitoring your system clipboard. Anything you copy will be sent to the server and relayed to all other connected clients.

---

## 4. Connect a Second Client

Open a third terminal (or use another device on the network):

```bash
./ncbp-client 192.168.1.100 -k "my-secret-passphrase" -n "Laptop"
```

Both clients are now connected. The server shows:

```
[INFO] Client authenticated: Laptop (session #2)
```

---

## 5. Sync Clipboards

1. On Client A, copy any text to your clipboard (Ctrl+C in most applications).
2. Within one second, Client B receives the text and pastes it into its local clipboard.
3. On Client B, press Ctrl+V anywhere — you will see the text from Client A.

The sync works in both directions. Copy on either client and the other receives it instantly.

---

## 6. Interactive Mode

For manual text entry instead of clipboard monitoring, use the `-i` flag:

```bash
./ncbp-client 192.168.1.100 -k "my-secret-passphrase" -i
```

You can now type text directly and press Enter to send it. Available commands:

| Command | Action |
|---|---|
| `/list` | Show numbered list of connected devices |
| `/peers` | Same as `/list` |
| `/send-to` | Pick which peers to send to (interactive picker) |
| `/send-to Laptop,Phone` | Send only to named peers |
| `/send-to all` | Send to all peers (broadcast) |
| `/recv-from` | Pick which peers to receive from (interactive picker) |
| `/recv-from Laptop` | Receive only from named peers |
| `/recv-from all` | Receive from all peers |
| `/filters` | Show active send/receive filters |
| `/mode` | Show current mode (send/receive/both) |
| `/quit` | Disconnect |

Example session:

```
> Hello from my desktop
[sent 23 bytes]

> /list
  Connected devices:
    1) Laptop [send-to]
    2) Phone

> /send-to 2
  Send-to: Phone

> This only goes to Phone
[sent 24 bytes to 1 target]
```

---

## 7. Auto-Discover the Server

If the server is running with mDNS enabled (the default), clients can find it automatically without knowing the IP address:

```bash
./ncbp-client --discover -k "my-secret-passphrase"
```

Output:

```
[INFO] Discovering NCBP servers via mDNS...
[INFO] Found: NCBP-Server at 192.168.1.100:31337
[INFO] Connected to 192.168.1.100:31337 (TLS)
```

This uses multicast DNS to find `_ncbp._tcp.local.` services on the local network.

---

## 8. Client Modes

You can restrict a client to send-only or receive-only:

```bash
# Only send clipboard changes, never receive
./ncbp-client 192.168.1.100 -k "secret" --mode send

# Only receive, never send local clipboard changes
./ncbp-client 192.168.1.100 -k "secret" --mode recv

# Default: both send and receive
./ncbp-client 192.168.1.100 -k "secret" --mode both
```

---

## 9. Peer Filtering

Send only to specific peers, or receive only from specific peers:

```bash
# Send clipboard only to "Laptop" and "Phone"
./ncbp-client 192.168.1.100 -k "secret" --send-to "Laptop,Phone"

# Only accept clipboard from "Desktop"
./ncbp-client 192.168.1.100 -k "secret" --recv-from "Desktop"
```

Filters can also be changed at runtime using the interactive commands described above.

---

## 10. Using the Desktop GUI

If GTK3 was detected during the build, you have graphical applications:

```bash
# Server GUI
./ncbp-server-gui

# Client GUI
./ncbp-client-gui
```

The server GUI lets you configure host, port, passphrase, TLS, and mDNS with form fields, then start and stop the server with a button click. Connected devices appear in a live table.

The client GUI provides the same connection form, plus a mode selector, a peer list with per-peer send-to and receive-from checkboxes, a text input for manual clipboard sends, a clipboard history panel, and a live event log.

See the [GUI Guide](gui-guide.md) for details.

---

## What Is Happening Under the Hood

When a client copies text:

1. The client detects the clipboard change (polling the system clipboard every second).
2. It computes a SHA-256 hash of the content and compares it to the last sent hash to avoid duplicates.
3. It builds a CLIP message: a 36-byte binary header (magic `0x4E42`, version, type, device ID, timestamp) followed by a TLV payload containing the content type, content hash, and text.
4. The message is sent over the TLS 1.3 connection to the server.
5. The server receives the CLIP, checks for target filtering, and broadcasts a CLIP_NOTIFY to all other authenticated clients (or only the targeted peers).
6. Each receiving client extracts the text and writes it to the local system clipboard.

Authentication uses a Pre-Shared Key derived from the passphrase via PBKDF2-HMAC-SHA256 with 100,000 iterations. During the HELLO handshake, the client proves knowledge of the PSK by computing HMAC-SHA256(PSK, random_nonce) — the passphrase itself is never sent over the wire.

All traffic is encrypted with TLS 1.3 using AES-256-GCM. The server auto-generates a self-signed X509 certificate at startup if none is provided.

For the full protocol specification, see [RFC_NCBP.md](../RFC_NCBP.md).

---

## Next Steps

- [Server Guide](server-guide.md) — Advanced server configuration, custom certificates, logging
- [Client Guide](client-guide.md) — All client options, targeted sending, receive filters
- [GUI Guide](gui-guide.md) — Desktop GUI features and usage
- [Security](security.md) — Threat model, PSK strength, TLS configuration details
