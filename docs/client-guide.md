# NCBP Client Guide

The NCBP client connects to an NCBP server and synchronizes clipboard content with other connected clients. It can monitor your system clipboard automatically, let you type text to send manually, filter which peers you communicate with, and operate in send-only or receive-only modes.

![Clipboard Sync Flow](diagrams/clip_sync_flow.png)

---

## Connecting to a Server

The client needs the server's address and the shared passphrase:

```bash
./ncbp-client 192.168.1.100 -k "my-secret-passphrase"
```

This connects to the server at `192.168.1.100:31337` over TLS, authenticates with the PSK, and starts clipboard synchronization in both directions.

### Common Connection Examples

```bash
# Default clipboard sync
./ncbp-client 192.168.1.100 -k "strongpass"

# Custom port
./ncbp-client 192.168.1.100 -p 9000 -k "strongpass"

# Set a device name (shown to other peers)
./ncbp-client 192.168.1.100 -k "strongpass" -n "Work-Laptop"

# Interactive mode (type text to send instead of monitoring clipboard)
./ncbp-client 192.168.1.100 -k "strongpass" -i

# Discover server automatically via mDNS
./ncbp-client --discover -k "strongpass"

# Without TLS (server must also have TLS disabled)
./ncbp-client 192.168.1.100 --no-tls -k "strongpass"

# Verbose logging
./ncbp-client 192.168.1.100 -k "strongpass" -v
```

---

## Clipboard Sync Mode (Default)

By default, the client runs two background threads:

1. **Clipboard monitor thread** — polls your system clipboard every second. When the content changes (detected by comparing SHA-256 hashes), it sends the new text to the server.
2. **Receive thread** — listens for CLIP_NOTIFY messages from the server. When clipboard content arrives from another peer, it writes it to your local clipboard.

This means you can copy text on one device and paste it on another within about a second, with no manual action required.

### Supported Clipboard Backends

| Platform | Read Command               | Write Command              |
|----------|----------------------------|----------------------------|
| Linux    | `xclip`, `xsel`, `wl-paste`| `xclip`, `xsel`, `wl-copy` |
| macOS    | `pbpaste`                  | `pbcopy`                   |

The client auto-detects the available clipboard tool. On Wayland, it prefers `wl-clipboard`; on X11, it prefers `xclip`.

---

## Interactive Mode

Interactive mode lets you type text directly to send, instead of monitoring the system clipboard:

```bash
./ncbp-client 192.168.1.100 -k "strongpass" -i
```

Once connected, you see a prompt. Type any text and press Enter to send it to all peers (or to your filtered targets). You also receive clipboard content from other peers, printed to your terminal.

Interactive mode supports runtime commands that start with `/`.

---

## mDNS Discovery

If the server has mDNS enabled (the default), you can find it without knowing its IP:

```bash
./ncbp-client --discover -k "strongpass"
```

The client sends a DNS-SD query for `_ncbp._tcp.local.` on the multicast group `224.0.0.251:5353`. If a server responds, the client extracts its IP address, port, and name from the DNS records and connects automatically.

Discovery times out after a few seconds if no server is found.

---

## Client Modes

The client supports three operating modes, set at startup or changed at runtime.

### Both (Default)

The client sends and receives clipboard content. This is the standard mode for two-way synchronization.

```bash
./ncbp-client 192.168.1.100 -k "strongpass" --mode both
```

### Send Only

The client sends clipboard changes to others but ignores incoming clipboard content. Useful for a device that should share its clipboard without being modified by others.

```bash
./ncbp-client 192.168.1.100 -k "strongpass" --mode send
```

### Receive Only

The client receives clipboard content from others but never sends its own. Useful for a display or monitoring station.

```bash
./ncbp-client 192.168.1.100 -k "strongpass" --mode recv
```

### Changing Mode at Runtime

In interactive mode, use `/mode` to see the current mode. The mode can also be changed in the GUI.

---

## Peer Targeting

By default, clipboard content is broadcast to all connected peers. You can restrict who you send to and who you receive from using filters.

### CLI Flags

Set filters at startup with comma-separated peer names:

```bash
# Only send to Laptop and Phone
./ncbp-client 192.168.1.100 -k "strongpass" --send-to "Laptop,Phone"

# Only receive from Desktop
./ncbp-client 192.168.1.100 -k "strongpass" --recv-from "Desktop"

# Combine both
./ncbp-client 192.168.1.100 -k "strongpass" --send-to "Laptop" --recv-from "Desktop,Phone"
```

### How Targeting Works

- **Send-to filter**: When set, CLIP messages include the target device IDs in the payload. The server reads these and routes the message only to the named devices. Unlisted peers never receive the data.
- **Recv-from filter**: This is client-side filtering. The client checks the source device ID of incoming CLIP_NOTIFY messages and silently drops those from peers not in the list.

When no filter is set, the behavior is broadcast (send to all, receive from all).

### Runtime Filter Commands

Filters can be changed while connected using interactive commands. See the next section.

---

## Interactive Commands

When running in interactive mode (`-i`), the following commands are available. All commands start with `/`.

### /list

Shows a numbered list of all connected peers, with active filter tags:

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

Controls which peers receive your clipboard content.

**No arguments** -- shows a numbered picker:

```
/send-to
  Pick peers to send to (numbers separated by spaces, 'all' to clear):
    1) Laptop
    2) Desktop
    3) Phone
  > 1 3
  Send-to: Laptop, Phone
```

**With numbers** -- select by list position:

```
/send-to 1 3
  Send-to: Laptop, Phone
```

**With names** -- select by device name:

```
/send-to Laptop,Phone
  Send-to: Laptop, Phone
```

**Mixed** -- numbers and names together:

```
/send-to 1,Desktop
  Send-to: Laptop, Desktop
```

**Clear filter** -- reset to broadcast:

```
/send-to all
  Send-to: all peers (broadcast)
```

### /recv-from

Controls which peers you accept clipboard content from. Same syntax as `/send-to`:

```
/recv-from
  Pick peers to receive from (numbers separated by spaces, 'all' to clear):
    1) Laptop
    2) Desktop
    3) Phone
  > 2
  Recv-from: Desktop
```

```
/recv-from all
  Recv-from: all peers
```

### /filters

Shows all active filters and the current mode:

```
/filters
  Mode: send+receive
  Send-to: Laptop, Phone
  Recv-from: Desktop
```

### /mode

Shows the current operating mode:

```
/mode
  Mode: send+receive
```

### /quit

Disconnects gracefully and exits:

```
/quit
```

---

## Content Integrity

Every CLIP message includes a SHA-256 hash of the clipboard content. The receiver independently hashes the received content and compares. If the hash does not match, the message is discarded. This prevents corrupted or tampered content from being applied to the local clipboard.

The hash is also used to detect duplicate content. If the clipboard content has not changed since the last send (same hash), the client does not send a redundant message.

---

## CLI Reference

| Flag / Option      | Short | Default       | Description                                      |
|--------------------|-------|---------------|--------------------------------------------------|
| (positional)       |       | (required)    | Server hostname or IP address                    |
| `--key`            | `-k`  | (required)    | Shared passphrase for PSK auth                   |
| `--port`           | `-p`  | `31337`       | Server TCP port                                  |
| `--name`           | `-n`  | hostname      | Device name (visible to other peers)             |
| `--mode`           |       | `both`        | Operating mode: `both`, `send`, or `recv`        |
| `--send-to`        |       | all           | Comma-separated peer names to send to            |
| `--recv-from`      |       | all           | Comma-separated peer names to receive from       |
| `--interactive`    | `-i`  | off           | Interactive mode (type text to send)             |
| `--discover`       |       | off           | Find server via mDNS instead of by address       |
| `--no-tls`         |       | TLS on        | Disable TLS encryption                           |
| `--verbose`        | `-v`  | off           | Enable debug-level logging                       |
| `--help`           | `-h`  |               | Show usage and exit                              |
