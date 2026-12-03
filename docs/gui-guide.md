# Desktop GUI Guide

NCBP includes GTK3-based desktop applications for both the server and client. These provide the same functionality as the CLI tools with a graphical interface: point-and-click configuration, live status updates, and visual peer management.

---

## Building the GUI

The GUI applications are built automatically when GTK3 development libraries are detected by CMake. If GTK3 is not installed, the CLI tools still build normally and the GUI is silently skipped.

### Installing GTK3

**Debian / Ubuntu:**

```bash
sudo apt install libgtk-3-dev
```

**Fedora:**

```bash
sudo dnf install gtk3-devel
```

**Arch Linux:**

```bash
sudo pacman -S gtk3
```

**macOS (Homebrew):**

```bash
brew install gtk+3
```

### Build

After installing GTK3, rebuild:

```bash
cd build
cmake ..
make -j$(nproc)
```

CMake will print:

```
-- GTK3 found -- building GUI applications
```

This produces two additional binaries alongside the CLI tools:

- `ncbp-server-gui` -- graphical server
- `ncbp-client-gui` -- graphical client

If GTK3 is not found, CMake prints:

```
-- GTK3 not found -- GUI applications will not be built
```

The CLI binaries (`ncbp-server`, `ncbp-client`) and library (`libncbp.a`) are unaffected.

---

## Server GUI

Launch from the build directory:

```bash
./ncbp-server-gui
```

### Window Layout

The server GUI uses a dark theme with a card-based layout. From top to bottom:

1. **Header bar** -- displays "NCBP Server" and a status indicator (STOPPED / RUNNING) in the title bar.

2. **Stats row** -- three stat cards showing at a glance:
   - **Clients** -- number of currently connected devices (cyan).
   - **Port** -- the listening port.
   - **TLS** -- whether TLS is enabled (green when active).

3. **Configuration card** -- fields for server settings:
   - **Bind address** -- the network interface to listen on. Default `0.0.0.0` (all interfaces).
   - **Port** -- TCP port. Default `31337`.
   - **Passphrase** -- the shared secret for PSK authentication. Displayed as dots.
   - **TLS 1.3 encryption** -- checkbox, enabled by default.
   - **mDNS service discovery** -- checkbox, enabled by default.
   - **Start Server** / **Stop Server** buttons.

4. **Connected Devices** -- a table listing every authenticated client with columns:
   - Device name
   - Session ID
   - Status (Online)

   This table updates automatically every 2 seconds.

5. **Event Log** -- a scrollable monospace text area showing timestamped log messages in green text. Logs include connection events, authentication results, clipboard relay activity, and errors.

### Usage

1. Adjust configuration fields as needed (or leave defaults).
2. Click **Start Server**. The status indicator changes to RUNNING and the configuration fields become read-only.
3. Clients appear in the Connected Devices table as they authenticate.
4. Watch the Event Log for activity.
5. Click **Stop Server** to shut down. All clients are disconnected and the configuration fields become editable again.

---

## Client GUI

Launch from the build directory:

```bash
./ncbp-client-gui
```

### Window Layout

The client GUI uses the same dark theme and card-based layout. From top to bottom:

1. **Header bar** -- displays "NCBP Client" and a status indicator (DISCONNECTED / CONNECTED).

2. **Connection card** -- fields for server connection:
   - **Server** -- hostname or IP of the NCBP server. Default `127.0.0.1`.
   - **Port** -- server port. Default `31337`.
   - **Passphrase** -- shared secret. Displayed as dots. Default `netclipboard`.
   - **Device name** -- your device's display name, shown to other peers. Placeholder: `My-Laptop`.
   - **TLS 1.3 encryption** -- checkbox, enabled by default.
   - **Connect** / **Disconnect** buttons.

3. **Mode card** -- radio buttons for the operating mode:
   - **Send + Receive** -- full two-way sync (default).
   - **Send Only** -- sends clipboard changes but ignores incoming content.
   - **Receive Only** -- receives content but never sends.

   Mode can be changed while connected; the change takes effect immediately.

4. **Peers card** -- a table of connected devices with two checkbox columns:
   - **Send To** -- when checked, your clipboard content is sent to this peer. Checked by default.
   - **Recv From** -- when checked, you accept clipboard content from this peer. Checked by default.
   - **Device** -- the peer's name.

   Uncheck a peer's Send To box to exclude them from your broadcasts. Uncheck Recv From to ignore their content. If all boxes are checked, no filter is applied (equivalent to broadcast/accept-all).

   The peer list refreshes every 2 seconds. Changes to checkboxes take effect immediately.

5. **Send Clipboard card** -- a text input field and Send button. Type text and press Enter (or click Send) to transmit it to your targeted peers. This works alongside automatic clipboard monitoring.

6. **Bottom row** -- two side-by-side panels:
   - **Clipboard History** (left) -- shows received clipboard entries with timestamps, source device name, and content. Displayed in purple monospace text.
   - **Event Log** (right) -- timestamped log messages in green monospace text, showing connections, disconnections, filter changes, and errors.

### Usage

1. Enter the server address, port, passphrase, and your device name.
2. Click **Connect**. The status indicator changes to CONNECTED and connection fields become read-only.
3. Select a mode if needed (defaults to Send + Receive).
4. As other clients connect, they appear in the Peers table. Use the checkboxes to control who you send to and receive from.
5. Clipboard sync is automatic. Any text you copy is sent to checked peers. Any text received from checked peers is applied to your local clipboard.
6. Use the Send Clipboard field to manually send specific text.
7. Click **Disconnect** to end the session.

---

## GUI vs CLI

The GUI applications wrap the same `libncbp` library as the CLI tools. They connect to the same servers, use the same protocol, and are fully interoperable. A GUI client can connect to a CLI server and vice versa.

| Feature                  | CLI                        | GUI                              |
|--------------------------|----------------------------|----------------------------------|
| Configuration            | Command-line flags         | Form fields                      |
| Peer filtering           | `/send-to`, `/recv-from`   | Checkboxes in peer table         |
| Mode selection           | `--mode` flag              | Radio buttons                    |
| Clipboard history        | Not displayed              | Scrollable list with timestamps  |
| Log output               | stderr                     | In-app log panel                 |
| Manual send              | Interactive mode (`-i`)    | Text input field                 |
| System tray / background | Run in terminal            | Window-based                     |

---

## Troubleshooting

### "GTK3 not found" During Build

Install the GTK3 development package for your distribution (see the Installing GTK3 section above), then re-run `cmake ..` and `make`.

### Window Does Not Appear

Ensure you have a display server running (X11 or Wayland). On headless servers or SSH sessions without X forwarding, the GUI cannot open a window. Use the CLI tools instead.

If running over SSH, enable X forwarding:

```bash
ssh -X user@host
./ncbp-client-gui
```

### Theme Looks Wrong

The GUI applies its own dark CSS theme. It is designed for GTK3 and may not render identically across all GTK themes or distributions. If widgets look broken, try running with the default GTK theme:

```bash
GTK_THEME=Adwaita:dark ./ncbp-client-gui
```
