# Contributing to NCBP

Thank you for your interest in contributing to the Network ClipBoard Protocol project. This guide explains how to set up your development environment, make changes, and submit them.

## Getting Started

1. Clone the repository and build from source:

```bash
git clone <repo-url>
cd NetClipboard
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Debug ..
make -j$(nproc)
```

2. Run the test suite to verify your environment:

```bash
./ncbp-tests
```

All 22 tests should pass before you begin making changes.

## Project Structure

```
NetClipboard/
├── include/ncbp/        # Public header files
│   ├── ncbp.h           # Master include
│   ├── protocol.h      # Wire format, constants, enums
│   ├── message.h       # Message builders and parsers
│   ├── crypto.h        # PSK, TLS, hashing
│   ├── io.h            # Connection I/O abstraction
│   ├── server.h        # Server types and API
│   ├── client.h        # Client types and API
│   ├── clipboard.h     # System clipboard access
│   ├── discovery.h     # mDNS/DNS-SD
│   └── log.h           # Logging macros and levels
├── src/                # Implementation files
│   ├── protocol.c      # Header pack/unpack, timestamps
│   ├── message.c       # Message construction and parsing
│   ├── crypto.c        # OpenSSL crypto operations
│   ├── io.c            # Socket/TLS read/write
│   ├── server.c        # Server accept loop, client handling
│   ├── client.c        # Client connect, receive, commands
│   ├── clipboard.c     # Platform clipboard integration
│   ├── discovery.c     # mDNS announcer and scanner
│   └── log.c           # Logging implementation
├── gui/                # GTK3 desktop GUI
│   ├── ncbp_server_gui.c
│   └── ncbp_client_gui.c
├── mobile/             # Mobile applications
│   ├── android/        # Kotlin + Jetpack Compose + JNI
│   └── ios/            # SwiftUI + C bridging
├── tests/              # Test suite
│   ├── test_main.c     # Test runner and framework
│   ├── test_protocol.c # Protocol tests
│   ├── test_message.c  # Message tests
│   └── test_integration.c # Integration tests
├── docs/               # Documentation
└── CMakeLists.txt      # Build system
```

## Development Guidelines

### Language and Standards

- Core library and CLI: **C11** (no C++ or GNU extensions)
- Desktop GUI: C11 with GTK3
- Android app: Kotlin + JNI bridge to C core
- iOS app: Swift + C bridging header
- Build system: CMake 3.16+

### Code Style

- 4-space indentation, no tabs
- Opening braces on the same line for functions and control structures
- `snake_case` for functions and variables
- `NCBP_UPPER_CASE` for constants and macros
- `ncbp_` prefix on all public symbols
- Typedefs end with `_t`

### Error Handling

- Functions return `0` on success, `-1` on failure
- Builder functions return `NULL` on failure
- Use `NCBP_ERROR(...)` for error logging, not `fprintf(stderr, ...)`
- Always check return values of OpenSSL functions

### Memory Management

- The caller owns and frees heap-allocated returns (documented in each function's header comment)
- Use `ncbp_msg_free()` for messages, standard `free()` for strings
- No global allocators or custom memory pools

### Thread Safety

- Protect shared state with `pthread_mutex_t`
- Use `g_idle_add()` for GTK callbacks from background threads
- The server's `clients_lock` mutex guards the client array
- The client's `peers_lock` mutex guards the peer list

## Making Changes

### Adding a New Message Type

1. Add the type constant to `enum ncbp_msg_type` in `include/ncbp/protocol.h`
2. Add builder and parser functions to `include/ncbp/message.h`
3. Implement them in `src/message.c`
4. Add handling in `src/server.c` (server-side dispatch) and/or `src/client.c`
5. Write tests in `tests/test_message.c` covering roundtrip serialization
6. Register the tests in `tests/test_main.c`

### Adding a New CLI Command

1. Add the command handler in the interactive command section of `src/client.c`
2. Update the `/help` output to document the new command
3. If the command affects peer filters, use `pthread_mutex_lock(&cli->peers_lock)`

### Modifying the Wire Protocol

The 36-byte header format is fixed for protocol version 1. Changes to the header require a version bump. Payload formats can be extended by appending new TLV fields after existing ones — older clients ignore unknown trailing bytes, maintaining backward compatibility.

### Adding a New Test

1. Create a `TEST(test_name)` function in the appropriate `tests/test_*.c` file
2. Add `RUN_TEST(test_name);` to the matching section in `tests/test_main.c`
3. Use the assertion macros: `ASSERT`, `ASSERT_EQ`, `ASSERT_NE`, `ASSERT_MEM_EQ`, `ASSERT_STR_EQ`
4. Return `0` for pass

## Testing Your Changes

```bash
cd build
cmake ..
make -j$(nproc)
./ncbp-tests
```

For manual testing, run a server and client in separate terminals:

```bash
# Terminal 1: start server
./ncbp-server -p 31337 -k "test-pass"

# Terminal 2: start client
./ncbp-client -s 127.0.0.1 -p 31337 -k "test-pass" -n "DevClient"
```

### Compiler Warnings

Build with warnings enabled — the CMakeLists.txt sets `-Wall -Wextra`. Fix all warnings before submitting. Common ones to watch for:

- Unused variables or parameters (use `(void)param;` for intentionally unused callback parameters)
- Missing return values
- Implicit function declarations (include the right header)
- Sign comparison warnings

## Submitting Changes

1. Create a feature branch from `main`
2. Make your changes in focused, logical commits
3. Run the full test suite and verify all 22 tests pass
4. If you added new functionality, add corresponding tests
5. Update documentation in `docs/` if the change affects user-facing behavior
6. Open a pull request with a clear description of what changed and why

### Commit Messages

Write concise commit messages that explain the purpose of the change:

```
Add CLIP_ACK message type for delivery confirmation

Implements the acknowledgment flow so senders know when their
clipboard content was received by the target device.
```

### Pull Request Checklist

- [ ] All existing tests pass (`./ncbp-tests` shows 22/22)
- [ ] New tests added for new functionality
- [ ] No new compiler warnings with `-Wall -Wextra`
- [ ] Documentation updated if applicable
- [ ] No breaking changes to the wire protocol (or version bumped if intentional)

## Areas Open for Contribution

- **Secret Send**: End-to-end encrypted ephemeral message delivery (designed but not yet implemented)
- **File transfer**: Extending CLIP to support binary file payloads
- **Windows support**: Platform clipboard integration for Windows (`clip.exe` / PowerShell)
- **Connection recovery**: Automatic reconnection with session resumption
- **Additional tests**: TLS connections, mDNS discovery, targeted delivery, recv-from filtering
