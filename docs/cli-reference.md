# CLI Reference

Complete command-line reference for NCBP server and client binaries.

---

## ncbp-server

The NCBP relay server. Accepts client connections, authenticates via PSK, and broadcasts clipboard content between authenticated peers.

### Synopsis

```
ncbp-server [OPTIONS]
```

### Options

| Flag | Long Form | Type | Default | Description |
|------|-----------|------|---------|-------------|
| `-k` | `--key` | string | `netclipboard` | Pre-shared passphrase for client authentication. All clients must use the same passphrase to connect. |
| `-p` | `--port` | integer | `31337` | TCP port to listen on. |
| | `--host` | string | `0.0.0.0` | Bind address. Use `0.0.0.0` for all interfaces or a specific IP to restrict. |
| `-n` | `--name` | string | `NCBP-Server` | Server name used in mDNS service announcements. |
| `-v` | `--verbose` | flag | off | Enable verbose debug logging to stderr. |
| | `--no-tls` | flag | off | Disable TLS encryption. Traffic is sent in plaintext. For testing only. |
| | `--no-mdns` | flag | off | Disable mDNS/DNS-SD service announcement. Clients must specify the server address manually. |
| `-h` | `--help` | flag | | Show usage information and exit. |

### Notes

- When TLS is enabled (the default), the server auto-generates a self-signed X509 certificate and private key in memory at startup. No certificate files are needed.
- The server supports up to 50 concurrent client connections.
- Each client connection is handled in its own thread.
- The server logs connection events, authentication results, and clip broadcasts to stderr.

---

## ncbp-client

The NCBP client. Connects to a server, synchronizes the system clipboard with other connected clients, and supports interactive text entry.

### Synopsis

```
ncbp-client [HOST] [OPTIONS]
```

If `HOST` is omitted and `--discover` is not used, the client defaults to `127.0.0.1`.

### Options

| Flag | Long Form | Type | Default | Description |
|------|-----------|------|---------|-------------|
| | (positional) | string | `127.0.0.1` | Server hostname or IP address. |
| `-k` | `--key` | string | `netclipboard` | Pre-shared passphrase. Must match the server's passphrase. |
| `-p` | `--port` | integer | `31337` | Server port to connect to. |
| `-n` | `--name` | string | hostname | Device name shown to other peers. Defaults to the system hostname. |
| `-i` | `--interactive` | flag | off | Enable interactive mode. Typed text is sent as clipboard content. Without this flag, the client monitors the system clipboard silently. |
| `-v` | `--verbose` | flag | off | Enable verbose debug logging. |
| | `--no-tls` | flag | off | Connect without TLS. The server must also have TLS disabled. |
| | `--discover` | flag | off | Use mDNS to find an NCBP server on the local network instead of specifying a host. |
| | `--mode` | string | `both` | Operating mode. One of `both`, `send`, or `recv`. See [Modes](#modes). |
| | `--send-to` | string | (all) | Comma-separated list of peer names to send clipboard content to. When set, only named peers receive your clips. |
| | `--recv-from` | string | (all) | Comma-separated list of peer names to accept clipboard content from. Clips from unlisted peers are ignored. |
| `-h` | `--help` | flag | | Show usage information and exit. |

### Modes

| Mode | Flag Value | Behavior |
|------|-----------|----------|
| Both | `both` | Sends clipboard changes to peers and receives their changes. The default. |
| Send only | `send` | Sends clipboard changes but ignores incoming clips from peers. |
| Receive only | `recv` | Receives clips from peers but does not send your clipboard changes. |

---

## Interactive Commands

When running in interactive mode (`-i`), the client accepts commands prefixed with `/`. Any other input is sent as clipboard content to connected peers.

### /list

Show a numbered list of all connected peers, with active filter tags.

```
/list
  Connected devices:
    1) Laptop [send-to]
    2) Desktop
    3) Phone [recv-from]
```

### /peers

Alias for `/list`.

### /send-to

Set which peers receive your clipboard content.

**Syntax:**

```
/send-to                    Show numbered peer list, pick interactively
/send-to all                Clear filter (broadcast to all)
/send-to Name1,Name2       Set by peer name
/send-to 1,3               Set by number from /list
/send-to 1,Desktop          Mix numbers and names
```

**Interactive picker** (no arguments):

```
/send-to
  Pick peers to send to (numbers separated by spaces, 'all' to clear):
    1) Laptop
    2) Desktop
    3) Phone
  > 1 3
  Send-to: Laptop, Phone
```

### /recv-from

Set which peers you accept clipboard content from. Same syntax as `/send-to`.

**Syntax:**

```
/recv-from                  Show numbered peer list, pick interactively
/recv-from all              Clear filter (accept from all)
/recv-from Name1            Set by name
/recv-from 2                Set by number
```

**Interactive picker:**

```
/recv-from
  Pick peers to receive from (numbers separated by spaces, 'all' to clear):
    1) Laptop
    2) Desktop
    3) Phone
  > 2
  Recv-from: Desktop
```

### /filters

Display current mode and active filters.

```
/filters
  Mode: send+receive
  Send-to: Laptop, Phone
  Recv-from: all peers
```

### /mode

Display the current operating mode.

```
/mode
  Mode: send+receive
```

### /quit

Disconnect from the server and exit the client.

```
/quit
```

---

## Exit Codes

| Code | Meaning |
|------|---------|
| `0` | Clean shutdown (normal exit or `/quit`). |
| `1` | Connection failed (server unreachable, DNS failure, refused). |
| `2` | Authentication failed (wrong passphrase). |
| `3` | TLS handshake failed (certificate error, version mismatch). |
| `4` | Server full (50 client limit reached). |
| `5` | Protocol error (version mismatch, malformed message). |

---

## Examples

### Basic clipboard sync between two machines

On the server machine:

```bash
./ncbp-server -k "office-secret"
```

On each client machine:

```bash
./ncbp-client 192.168.1.100 -k "office-secret"
```

Copy text on any client. It appears on every other client's clipboard automatically.

### Interactive mode for manual text sharing

```bash
./ncbp-client 192.168.1.100 -k "secret" -i -n "Alice"
```

Type text and press Enter to send. Use `/list` to see who is connected.

### Auto-discover server on LAN

```bash
./ncbp-client --discover -k "secret"
```

The client sends an mDNS query for `_ncbp._tcp.local.` and connects to the first server found.

### Send-only client (no clipboard writes)

```bash
./ncbp-client 192.168.1.100 -k "secret" --mode send
```

Your clipboard changes are shared with peers, but incoming clips are ignored.

### Receive-only client (no clipboard reads)

```bash
./ncbp-client 192.168.1.100 -k "secret" --mode recv
```

You receive clips from peers, but your clipboard is never read or broadcast.

### Targeted sending to specific peers

```bash
./ncbp-client 192.168.1.100 -k "secret" --send-to "Laptop,Phone"
```

Only "Laptop" and "Phone" receive your clipboard content. Other connected peers do not see it. This is enforced server-side.

### Filtered receiving

```bash
./ncbp-client 192.168.1.100 -k "secret" --recv-from "Admin-PC"
```

Only clipboard content from "Admin-PC" is accepted. Clips from other peers are silently ignored.

### Server on a custom port without mDNS

```bash
./ncbp-server -k "secret" -p 9000 --no-mdns --host 10.0.0.1
```

Binds to 10.0.0.1:9000, no mDNS announcement.

### Plaintext mode for local testing

```bash
./ncbp-server --no-tls -k "test"
./ncbp-client 127.0.0.1 --no-tls -k "test" -i
```

No encryption. Suitable for localhost debugging only.

### Verbose logging for debugging

```bash
./ncbp-server -k "secret" -v
./ncbp-client 192.168.1.100 -k "secret" -v
```

Both sides print detailed protocol messages, TLS negotiation steps, and message hex dumps.

### Named server with mDNS

```bash
./ncbp-server -k "secret" -n "Engineering-Lab"
```

Announced via mDNS as "Engineering-Lab". Clients using `--discover` see this name.

### Multiple filters combined

```bash
./ncbp-client 192.168.1.100 -k "secret" \
    --mode both \
    --send-to "Server-Room,Dev-PC" \
    --recv-from "Admin"
```

Sends clips only to "Server-Room" and "Dev-PC". Receives clips only from "Admin". All other traffic is filtered.
