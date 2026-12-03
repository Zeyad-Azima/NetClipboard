# NetClipboard

Real-time clipboard synchronization across devices on a local network.

NetClipboard implements **NCBP** (Network ClipBoard Protocol), a custom binary protocol for instant, encrypted clipboard sharing between Windows, Linux, macOS, Android, and iOS devices over TCP.

## Features

- **Cross-platform** — Windows, Linux (X11/Wayland), macOS, Android, iOS
- **Encrypted** — Mandatory TLS 1.3 with AES-256-GCM on all connections
- **Authenticated** — Pre-Shared Key via PBKDF2-HMAC-SHA256 (100K iterations)
- **Auto-discovery** — mDNS service announcement and discovery on the LAN
- **Lightweight** — Pure C, single static library (~50 KB), no runtime dependencies beyond OpenSSL
- **Flexible** — Send-only, receive-only, or bidirectional modes with per-peer filtering
- **Desktop GUI** — GTK3 graphical interface for server and client (Linux/macOS)
- **Interactive mode** — Manual text entry with runtime peer management commands

## Quick Start

### Build

```bash
git clone https://github.com/Zeyad-Azima/NetClipboard.git
cd NetClipboard
mkdir build && cd build
cmake ..
make -j$(nproc)
```

### Start a Server

```bash
./ncbp-server -k "my-secret-passphrase"
```

### Connect a Client

```bash
./ncbp-client 192.168.1.100 -k "my-secret-passphrase"
```

Or auto-discover the server on the network:

```bash
./ncbp-client --discover -k "my-secret-passphrase"
```

Copy text on one device — it appears on the clipboard of every other connected device within a second.

## Supported Platforms

| Platform | Compiler | Clipboard | Threading | Discovery |
|---|---|---|---|---|
| Linux (X11) | GCC / Clang | xclip, xsel | pthreads | mDNS (ifaddrs) |
| Linux (Wayland) | GCC / Clang | wl-clipboard | pthreads | mDNS (ifaddrs) |
| macOS | Clang (Xcode) | pbcopy / pbpaste | pthreads | mDNS (ifaddrs) |
| Windows | MSVC / MinGW | Win32 Clipboard API | Win32 Threads | mDNS (GetAdaptersAddresses) |
| Android | NDK (Clang) | ClipboardManager (JNI) | pthreads | mDNS (ifaddrs) |
| iOS | Clang (Xcode) | UIPasteboard (Swift bridge) | pthreads | mDNS (ifaddrs) |

## Building on Each Platform

### Linux

```bash
# Prerequisites
sudo apt install build-essential cmake libssl-dev    # Debian/Ubuntu
sudo dnf install gcc cmake openssl-devel             # Fedora/RHEL
sudo pacman -S base-devel cmake openssl              # Arch

# Build
mkdir build && cd build
cmake ..
make -j$(nproc)

# Optional: GTK3 GUI
sudo apt install libgtk-3-dev   # then rebuild
```

### macOS

```bash
brew install cmake openssl@3
mkdir build && cd build
cmake .. -DOPENSSL_ROOT_DIR=$(brew --prefix openssl@3)
make -j$(sysctl -n hw.ncpu)
```

### Windows

**Visual Studio (MSVC):**

1. Install [Visual Studio 2019+](https://visualstudio.microsoft.com/) with "Desktop development with C++"
2. Install [CMake](https://cmake.org/download/) (3.16+)
3. Install OpenSSL via [vcpkg](https://github.com/microsoft/vcpkg) or the [Shining Light installer](https://slproweb.com/products/Win32OpenSSL.html)

```cmd
mkdir build && cd build

:: With vcpkg
cmake .. -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake

:: Or with manually installed OpenSSL
cmake .. -DOPENSSL_ROOT_DIR=C:/OpenSSL-Win64

cmake --build . --config Release
```

**MinGW / MSYS2:**

```bash
pacman -S mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-openssl
mkdir build && cd build
cmake .. -G "MinGW Makefiles"
mingw32-make -j$(nproc)
```

### Android

Requires Android Studio with NDK. See [docs/mobile-guide.md](docs/mobile-guide.md).

### Run Tests

```bash
cd build
./ncbp-tests          # Linux/macOS
ncbp-tests.exe        # Windows
```

All 22 tests should pass, including 4 integration tests (connect, auth failure, clipboard broadcast, peer join notification).

## Architecture

```
┌──────────┐     TLS 1.3     ┌──────────────┐     TLS 1.3     ┌──────────┐
│ Client A ├─────────────────┤  NCBP Server  ├─────────────────┤ Client B │
│ (Linux)  │   port 31337    │   (Relay)     │   port 31337    │ (Windows)│
└──────────┘                 └──────┬───────┘                 └──────────┘
                                    │
                              TLS 1.3│
                                    │
                             ┌──────┴───────┐
                             │   Client C   │
                             │   (macOS)    │
                             └──────────────┘
```

- **Server** — Stateless relay that authenticates clients and broadcasts clipboard updates
- **Client** — Monitors the local clipboard, sends changes to the server, and applies received updates
- **Protocol** — Custom binary format: 36-byte header + TLV payload, 13 message types
- **Security** — TLS 1.3 mandatory, PSK authentication, auto-generated X509 certificates

## Protocol

NCBP is specified as an IETF Internet-Draft. The full specification is in [RFC_NCBP.md](RFC_NCBP.md) and [`draft-azima-ncbp-00.xml`](draft-azima-ncbp-00.xml).

**Header format** (36 bytes):

| Offset | Size | Field |
|--------|------|-------|
| 0 | 2 | Magic (`0x4E42`) |
| 2 | 1 | Version |
| 3 | 1 | Message type |
| 4 | 2 | Flags |
| 6 | 2 | Message ID |
| 8 | 4 | Payload length |
| 12 | 8 | Timestamp (Unix ms) |
| 20 | 16 | Device ID (UUID) |

**Message types:** HELLO, WELCOME, AUTH_CHALLENGE, AUTH_RESPONSE, CLIP, CLIP_NOTIFY, CLIP_ACK, PING, PONG, ERROR, PEER_JOIN, PEER_LEAVE, BYE

## Project Structure

```
NetClipboard/
├── include/ncbp/        Public API headers
│   ├── platform.h       Cross-platform abstraction layer
│   ├── protocol.h       Binary header, message types
│   ├── message.h        Message construction/parsing
│   ├── crypto.h         TLS, PSK, certificate generation
│   ├── io.h             Connection read/write
│   ├── server.h         Relay server
│   ├── client.h         Client state machine
│   ├── clipboard.h      Platform clipboard access
│   ├── discovery.h      mDNS announcement/discovery
│   ├── log.h            Logging
│   ├── getopt.h         Portable getopt_long
│   └── ncbp.h           Umbrella header
├── src/                 Library implementation
├── cmd/                 CLI entry points
├── gui/                 GTK3 desktop GUI (Linux/macOS)
├── mobile/
│   ├── android/         Android client (Kotlin + JNI)
│   └── ios/             iOS client (SwiftUI + C bridge)
├── tests/               Test suite (22 tests)
├── docs/                Full documentation
├── RFC_NCBP.md          Protocol specification
├── ROADMAP.md           Development roadmap
└── CMakeLists.txt       Build system
```

## Documentation

Full documentation is in the [`docs/`](docs/) directory:

- [Installation](docs/installation.md) — Prerequisites and platform-specific setup
- [Quick Start](docs/quickstart.md) — Five-minute getting started guide
- [Building](docs/building.md) — CMake build options, cross-compilation, troubleshooting
- [Server Guide](docs/server-guide.md) — Server configuration, custom TLS certificates, logging
- [Client Guide](docs/client-guide.md) — Client modes, peer filtering, interactive commands
- [CLI Reference](docs/cli-reference.md) — All command-line flags
- [GUI Guide](docs/gui-guide.md) — GTK3 desktop applications
- [Mobile Guide](docs/mobile-guide.md) — Android and iOS builds
- [Architecture](docs/architecture.md) — System design and message flow
- [Security](docs/security.md) — Threat model, PSK strength, TLS details
- [Protocol Overview](docs/protocol-overview.md) — Wire format with examples
- [API Reference](docs/api-reference.md) — libncbp public API
- [Testing](docs/testing.md) — Test suite structure
- [Contributing](docs/contributing.md) — Code style and contribution guide

## Default Port

NCBP uses TCP port **31337** by default. Configurable with `-p`/`--port`.

## License

Copyright (c) 2024-2025 Zeyad Abdelazim. All rights reserved.
