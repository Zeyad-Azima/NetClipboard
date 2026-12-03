# NCBP Documentation

The Network ClipBoard Protocol (NCBP) is a custom binary network protocol for real-time clipboard synchronization across devices on a shared network. It supports Windows, Linux, macOS, Android, and iOS. NCBP uses a client-server relay architecture over TCP with mandatory TLS 1.3 encryption, Pre-Shared Key authentication, and mDNS service discovery. The entire implementation is written in pure C with a platform abstraction layer and no dependencies beyond OpenSSL.

![NCBP Architecture Overview](diagrams/architecture_overview.png)

---

## Table of Contents

### Getting Started

- [Installation](installation.md) — Prerequisites, platform-specific setup, building from source
- [Quick Start](quickstart.md) — Get a server and two clients sharing clipboards in five minutes

### User Guides

- [Server Guide](server-guide.md) — Running and configuring the NCBP relay server
- [Client Guide](client-guide.md) — Connecting clients, clipboard modes, peer filtering, interactive commands
- [GUI Guide](gui-guide.md) — Using the GTK3 desktop applications for server and client
- [Mobile Guide](mobile-guide.md) — Building and using the Android and iOS clients

### Concepts

- [Architecture](architecture.md) — System design, message flow, threading model, relay topology
- [Security](security.md) — TLS configuration, PSK derivation, authentication protocol, threat model
- [Protocol Overview](protocol-overview.md) — Binary header format, message types, payload framing, wire examples

### Reference

- [CLI Reference](cli-reference.md) — All command-line flags and options for `ncbp-server` and `ncbp-client`
- [Configuration](configuration.md) — Defaults, environment variables, tunable constants
- [Troubleshooting](troubleshooting.md) — Common errors, connectivity issues, debugging steps

### Development

- [Building](building.md) — CMake build system details, cross-compilation, build options
- [Testing](testing.md) — Test suite structure, running tests, adding new tests
- [API Reference](api-reference.md) — libncbp public API: headers, functions, data types
- [Contributing](contributing.md) — Code style, project conventions, how to submit changes

---

## Project Documents

| Document | Description |
|---|---|
| [README.md](../README.md) | Project overview and quick reference |
| [RFC_NCBP.md](../RFC_NCBP.md) | Full protocol specification in RFC format |
| [ROADMAP.md](../ROADMAP.md) | Development roadmap and planned features |

---

## Project Structure

```
NetClipboard/
├── include/ncbp/        C library headers (public API)
│   ├── platform.h       Cross-platform abstraction (sockets, threads, filesystem)
│   ├── getopt.h         Portable getopt_long (wraps system or bundled impl)
│   └── ...              Protocol, message, crypto, I/O, clipboard, discovery, log
├── src/                C library implementation
├── cmd/                CLI entry points (ncbp-server, ncbp-client)
├── gui/                GTK3 desktop GUI applications (Linux/macOS)
├── mobile/
│   ├── android/        Android client (Kotlin + JNI)
│   └── ios/            iOS client (SwiftUI + C bridge)
├── tests/              Test suite (22 tests)
├── docs/               This documentation
├── certs/              Auto-generated TLS certificates
├── RFC_NCBP.md          Protocol specification
├── ROADMAP.md          Development roadmap
└── CMakeLists.txt      Build system
```
