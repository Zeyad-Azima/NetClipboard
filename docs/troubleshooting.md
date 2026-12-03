# Troubleshooting

Solutions for common issues with the NCBP server, client, GUI, and mobile apps.

---

## Connection Issues

### Client cannot connect to server

**Symptoms:** Client hangs on connect or prints "Connection refused" / "Connection timed out."

**Checks:**

1. **Server is running.** Confirm the server process is active (`ps aux | grep ncbp-server`).
2. **Correct address and port.** Verify the IP address and port match. The default port is 31337.
3. **Firewall.** The server machine's firewall must allow inbound TCP on the NCBP port:
   ```bash
   # Linux (ufw)
   sudo ufw allow 31337/tcp

   # Linux (iptables)
   sudo iptables -A INPUT -p tcp --dport 31337 -j ACCEPT
   ```
4. **Network reachability.** Ping the server from the client machine: `ping 192.168.1.100`. If ping fails, the machines are not on the same network or a router/VLAN is blocking traffic.
5. **Bind address.** If the server uses `--host` with a specific IP, the client must connect to that exact address. Use `--host 0.0.0.0` to listen on all interfaces.
6. **TLS mismatch.** Both sides must agree on TLS. If the server runs with `--no-tls`, the client must also use `--no-tls`, and vice versa.

### Authentication failed

**Symptoms:** Client connects but receives "Authentication failed" error and disconnects.

**Cause:** The passphrase does not match. NCBP derives a PSK from the passphrase using PBKDF2-HMAC-SHA256 with 100,000 iterations and the fixed salt `NCBP-v1-salt`. Even a single character difference produces a completely different key.

**Fix:** Ensure the `-k` passphrase is identical on server and client, including case and whitespace. If the passphrase contains spaces or special characters, quote it:

```bash
./ncbp-server -k "my complex passphrase!"
./ncbp-client 192.168.1.100 -k "my complex passphrase!"
```

### Server full

**Symptoms:** Client receives "Server full" error.

**Cause:** The server has reached its maximum of 50 concurrent authenticated clients.

**Fix:** Disconnect unused clients or increase `NCBP_MAX_CLIENTS` in `include/ncbp/protocol.h` and rebuild.

---

## TLS Errors

### TLS handshake failed

**Symptoms:** "SSL_connect failed" or "TLS handshake error" in verbose output.

**Checks:**

1. **OpenSSL version.** NCBP requires OpenSSL 1.1.1 or later for TLS 1.3 support. Check with `openssl version`.
2. **Both sides using TLS.** A TLS client cannot connect to a non-TLS server and vice versa.
3. **Self-signed certificates.** NCBP generates self-signed certificates. The client does not verify the server certificate by default. If you have added certificate verification, the self-signed cert will be rejected.

### Certificate-related warnings

The server auto-generates a self-signed X509 certificate at startup. This is expected and secure for LAN use. The certificate lives only in memory and is not written to disk. If you see OpenSSL warnings about self-signed certificates, they can be safely ignored for NCBP's use case.

---

## Clipboard Not Syncing

### No clipboard changes detected

**Symptoms:** Client is connected and running, but copying text does not trigger a sync.

**Checks:**

1. **Clipboard tool installed.** NCBP reads and writes the system clipboard using external tools. Install one:

   | Platform | Install |
   |----------|---------|
   | Linux (X11) | `sudo apt install xclip` or `sudo apt install xsel` |
   | Linux (Wayland) | `sudo apt install wl-clipboard` |
   | macOS | Built-in (`pbcopy`/`pbpaste`). No action needed. |

2. **Display session.** On Linux, clipboard tools require an active display session. If running over SSH without X forwarding, clipboard access fails silently.

3. **Mode.** Confirm the client is not in `recv` mode (`--mode recv` or `/mode` shows "receive-only"). In receive-only mode, clipboard monitoring is disabled.

4. **Wayland vs X11.** On Wayland, only `wl-copy`/`wl-paste` from the `wl-clipboard` package work. `xclip` and `xsel` are X11 tools and may not function under a Wayland compositor. Check your session type:
   ```bash
   echo $XDG_SESSION_TYPE
   ```

### Received clips not appearing on clipboard

**Symptoms:** Other clients send clips but your clipboard does not update.

**Checks:**

1. **Mode.** Confirm you are not in `send` mode.
2. **Recv-from filter.** Check `/filters` -- if recv-from is set, only clips from listed peers are accepted.
3. **Clipboard write failure.** Run `echo test | xclip -selection clipboard` manually. If this fails, the clipboard tool is not working.

---

## mDNS Discovery

### Client cannot find server via --discover

**Symptoms:** `--discover` times out with no server found.

**Checks:**

1. **Server mDNS enabled.** Confirm the server is running without `--no-mdns`.
2. **Same subnet.** mDNS uses multicast (224.0.0.251:5353). Both machines must be on the same Layer 2 network segment. Multicast does not cross routers by default.
3. **Firewall.** UDP port 5353 must be open for multicast on both machines:
   ```bash
   sudo ufw allow 5353/udp
   ```
4. **Multicast support.** Some Wi-Fi access points or managed switches filter multicast traffic. Try connecting the machines to the same unmanaged switch or verify multicast settings on the access point.
5. **Virtual machines.** VM network adapters in NAT mode typically block multicast. Use bridged networking instead.

---

## GUI Issues

### Server or client GUI does not launch

**Symptoms:** Running `./ncbp-server-gui` or `./ncbp-client-gui` produces an error or nothing happens.

**Checks:**

1. **GTK3 installed.** The GUI binaries require GTK3 runtime libraries:
   ```bash
   # Debian/Ubuntu
   sudo apt install libgtk-3-0

   # Fedora
   sudo dnf install gtk3

   # Arch
   sudo pacman -S gtk3
   ```

2. **Display server.** The GUI requires an active display. It does not run in a headless terminal or over plain SSH. Use X forwarding (`ssh -X`) or a VNC/RDP session.

3. **Wayland compatibility.** If the GUI crashes under Wayland, try forcing the X11 backend:
   ```bash
   GDK_BACKEND=x11 ./ncbp-server-gui
   ```

### GUI built but binaries missing

If `ncbp-server-gui` and `ncbp-client-gui` are not produced by `make`, GTK3 development headers were not found at cmake time. Install them and re-run cmake:

```bash
# Debian/Ubuntu
sudo apt install libgtk-3-dev
cd build && cmake .. && make -j$(nproc)
```

The cmake output should show `GTK3 found -- building GUI applications`.

---

## Build Errors

### OpenSSL not found

**Symptoms:** cmake reports `Could NOT find OpenSSL`.

**Fix:** Install OpenSSL development headers:

```bash
# Debian/Ubuntu
sudo apt install libssl-dev

# Fedora
sudo dnf install openssl-devel

# Arch
sudo pacman -S openssl

# macOS
brew install openssl
export OPENSSL_ROOT_DIR=$(brew --prefix openssl)
```

### CMake version too old

**Symptoms:** `CMake 3.16 or higher is required. You are running version 3.x.x`

**Fix:** Install a newer CMake:

```bash
# Debian/Ubuntu
sudo apt install cmake

# Or download from cmake.org
wget https://github.com/Kitware/CMake/releases/download/v3.28.1/cmake-3.28.1-linux-x86_64.sh
chmod +x cmake-3.28.1-linux-x86_64.sh
sudo ./cmake-3.28.1-linux-x86_64.sh --prefix=/usr/local --skip-license
```

### Compiler warnings treated as errors

NCBP compiles with `-Wall -Wextra -Wpedantic`. If your compiler version differs from the development version, it may produce additional warnings. These are not errors unless you have added `-Werror` to your build flags.

---

## Mobile Issues

### Android: NDK build fails

**Symptoms:** Gradle sync fails with "NDK not found" or CMake errors.

**Checks:**

1. Install the NDK via Android Studio: **Settings > Languages & Frameworks > Android SDK > SDK Tools > NDK (Side by side)**.
2. Install CMake via the same panel.
3. Confirm `ndk.dir` is set in `local.properties` or the NDK is on the PATH.

### Android: OpenSSL not found

**Symptoms:** NDK CMake reports `OpenSSL headers not found`.

**Fix:** Place prebuilt OpenSSL libraries in `mobile/android/openssl/` following the structure described in `mobile-guide.md`. The CMakeLists.txt expects `openssl/include/openssl/ssl.h` and `openssl/lib/<abi>/libssl.a`.

### iOS: Bridging header not found

**Symptoms:** Xcode reports `bridging header not found`.

**Fix:** In the Xcode build settings for the NCBP target, set **Objective-C Bridging Header** to `NCBP/Bridge/ncbp-Bridging-Header.h`. The path is relative to the project root.

### Mobile: cannot connect to server

**Symptoms:** The mobile app shows "Connection failed."

**Checks:**

1. The server and mobile device are on the same Wi-Fi network.
2. The server's firewall allows port 31337.
3. For Android emulator, use `10.0.2.2` to reach the host machine.
4. For iOS Simulator, use `127.0.0.1` for a server on the same Mac.
5. If using TLS, the server must be running with TLS enabled (the default).

---

## FAQ

**Q: Can I run multiple servers on one machine?**

Yes, use different ports:

```bash
./ncbp-server -k "key1" -p 31337
./ncbp-server -k "key2" -p 31338
```

**Q: Can a client connect to multiple servers?**

No. Each client process connects to one server. Run multiple client processes to connect to different servers.

**Q: Is clipboard content stored on the server?**

No. The server relays messages in real time. It does not log, cache, or persist clipboard content. When a CLIP message arrives, it is forwarded to peers and discarded.

**Q: Does NCBP work across the internet?**

Technically yes, if the server port is reachable from the internet (port forwarding, public IP, or VPN). However, NCBP is designed for trusted LAN environments. The self-signed TLS certificate does not protect against active man-in-the-middle attacks over the internet. For internet use, consider placing the server behind a VPN.

**Q: What is the maximum clipboard size?**

1 MiB (1,048,576 bytes) per message, defined by `NCBP_MAX_PAYLOAD` in the protocol.

**Q: Does NCBP support file transfer or images?**

The current version supports text content only (`NCBP_CONTENT_TEXT_PLAIN`). The protocol is designed with content type extensibility, and image/file support is planned for a future version.

**Q: Can I change the PSK salt or iteration count?**

These are protocol constants defined in `include/ncbp/protocol.h`. Changing them requires rebuilding all binaries. All clients and the server must use the same values or authentication fails.

**Q: How do I see which clients are connected?**

On the server CLI, connection and disconnection events are logged to stderr. In the server GUI, the connected devices table updates every 2 seconds. On a client, use the `/list` or `/peers` command in interactive mode.
