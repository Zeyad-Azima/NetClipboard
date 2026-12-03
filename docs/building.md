# Building NCBP

This guide covers building the NCBP project from source on all supported platforms.

## Quick Build

```bash
mkdir build && cd build
cmake ..
make -j$(nproc)
```

This produces all binaries in the `build/` directory.

## Prerequisites

| Dependency       | Minimum Version | Platform    | Purpose                              |
|------------------|-----------------|-------------|--------------------------------------|
| CMake            | 3.16            | All         | Build system                         |
| GCC or Clang     | C11 support     | Linux/macOS | Compiler                             |
| MSVC or MinGW    | VS 2019+        | Windows     | Compiler                             |
| OpenSSL          | 1.1.1           | All         | TLS 1.3, PBKDF2, HMAC, SHA-256, X509|
| pthreads         | POSIX           | Linux/macOS | Threading                            |
| Win32 API        | —               | Windows     | Threading, clipboard, mDNS discovery |
| GTK 3 (optional) | 3.20            | Linux/macOS | Desktop GUI applications             |
| pkg-config       | any             | Linux/macOS | GTK3 detection                       |

### Installing Prerequisites

**Debian / Ubuntu / Kali:**

```bash
sudo apt install build-essential cmake libssl-dev
# For GUI:
sudo apt install libgtk-3-dev
```

**Fedora / RHEL:**

```bash
sudo dnf install gcc cmake openssl-devel
# For GUI:
sudo dnf install gtk3-devel
```

**Arch Linux:**

```bash
sudo pacman -S base-devel cmake openssl
# For GUI:
sudo pacman -S gtk3
```

**macOS (Homebrew):**

```bash
brew install cmake openssl@3
export PKG_CONFIG_PATH="/opt/homebrew/opt/openssl@3/lib/pkgconfig"
# For GUI:
brew install gtk+3
```

**Windows (MSVC + vcpkg):**

```cmd
vcpkg install openssl:x64-windows
```

Or install OpenSSL from the [Shining Light installer](https://slproweb.com/products/Win32OpenSSL.html).

**Windows (MSYS2 / MinGW):**

```bash
pacman -S mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-openssl
```

### Clipboard Tools

NCBP uses platform-native clipboard access. On Linux, install at least one clipboard tool:

| Platform         | Tool            | Install                             |
|------------------|-----------------|-------------------------------------|
| Linux (X11)      | xclip           | `sudo apt install xclip`            |
| Linux (X11)      | xsel            | `sudo apt install xsel`             |
| Linux (Wayland)  | wl-clipboard    | `sudo apt install wl-clipboard`     |
| macOS            | pbcopy/pbpaste  | Built-in, no install needed         |
| Windows          | Win32 API       | Built-in, no install needed         |

On macOS and Windows, clipboard access is built in and requires no additional tools. NCBP auto-detects the available clipboard backend at runtime.

## Build Options

### Build Types

```bash
# Debug (default) - includes debug symbols, no optimization
cmake -DCMAKE_BUILD_TYPE=Debug ..

# Release - optimized, no debug symbols
cmake -DCMAKE_BUILD_TYPE=Release ..

# RelWithDebInfo - optimized with debug symbols
cmake -DCMAKE_BUILD_TYPE=RelWithDebInfo ..
```

### Windows Build

**Visual Studio (MSVC):**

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
mkdir build && cd build
cmake .. -G "MinGW Makefiles"
mingw32-make -j$(nproc)
```

On Windows, the build automatically links `ws2_32` (Winsock 2) and `iphlpapi` (network adapter enumeration for mDNS). A bundled `getopt_long` implementation is compiled since MSVC does not provide `<getopt.h>`. The GTK3 GUI is not built on Windows.

### Compiler Selection

```bash
# Use Clang instead of GCC (Linux/macOS)
cmake -DCMAKE_C_COMPILER=clang ..
```

### Custom OpenSSL Location

```bash
# Point to a non-system OpenSSL installation
cmake -DOPENSSL_ROOT_DIR=/opt/openssl ..
```

### Install Prefix

```bash
cmake -DCMAKE_INSTALL_PREFIX=/usr/local ..
```

## Output Artifacts

After a successful build, the `build/` directory contains:

| Artifact           | Type              | Description                        |
|--------------------|-------------------|------------------------------------|
| `libncbp.a`         | Static library    | Core NCBP library for linking       |
| `ncbp-server`       | Executable        | CLI server binary                  |
| `ncbp-client`       | Executable        | CLI client binary                  |
| `ncbp-tests`        | Executable        | Test suite (22 tests)              |
| `ncbp-server-gui`   | Executable        | GTK3 server GUI (if GTK3 found)    |
| `ncbp-client-gui`   | Executable        | GTK3 client GUI (if GTK3 found)    |

## Building the GUI

The GTK3 GUI is built automatically when GTK3 development headers are detected. CMake reports this during configuration:

```
-- GTK3 found -- building GUI applications
```

If GTK3 is not installed, CMake prints:

```
-- GTK3 not found -- GUI applications will not be built
```

The CLI binaries (`ncbp-server`, `ncbp-client`) are always built regardless of GTK3 availability.

## Building Mobile Apps

Mobile builds require platform-specific toolchains:

- **Android:** Android Studio + NDK + prebuilt OpenSSL for Android
- **iOS:** Xcode + OpenSSL framework

See [mobile-guide.md](mobile-guide.md) for detailed instructions. The mobile projects are in `mobile/android/` and `mobile/ios/`.

## Static Library

The default build produces `libncbp.a`, a static library. To use it in your own project:

```cmake
# In your CMakeLists.txt
add_subdirectory(path/to/NetClipboard)
target_link_libraries(your_app PRIVATE ncbp)
```

Or link manually:

```bash
gcc my_app.c -I/path/to/NetClipboard/include -L/path/to/build -lncbp -lssl -lcrypto -lpthread -o my_app
```

## Installing

```bash
cd build
sudo make install
```

By default, this installs to `/usr/local/`:

| Component          | Destination              |
|--------------------|--------------------------|
| `ncbp-server`       | `/usr/local/bin/`        |
| `ncbp-client`       | `/usr/local/bin/`        |
| `ncbp-server-gui`   | `/usr/local/bin/`        |
| `ncbp-client-gui`   | `/usr/local/bin/`        |
| `libncbp.a`         | `/usr/local/lib/`        |
| Header files       | `/usr/local/include/ncbp/`|

## Verifying the Build

Run the test suite to confirm everything is working:

```bash
cd build
./ncbp-tests
```

Expected output:

```
NCBP Test Suite
==============

[Protocol]
  test_header_pack_unpack                            PASS
  ...
[Crypto]
  ...
[Messages]
  ...
[Integration]
  ...

==============
Results: 22/22 passed
```

## Troubleshooting Build Issues

**OpenSSL not found:**

```
Could NOT find OpenSSL
```

Install OpenSSL development headers. On Debian/Ubuntu: `sudo apt install libssl-dev`. On Windows with vcpkg: `vcpkg install openssl:x64-windows`. On Windows with a manual install, pass `-DOPENSSL_ROOT_DIR=C:/OpenSSL-Win64`.

**Wrong CMake version:**

```
CMake 3.16 or higher is required
```

Upgrade CMake: `sudo apt install cmake` or install from https://cmake.org.

**Linker errors with pthreads (Linux/macOS):**

Ensure your system has POSIX thread support. On Linux this is standard. On some minimal systems, install `libc6-dev`.

**Winsock/ws2_32 linker errors (Windows):**

The CMake build links `ws2_32` and `iphlpapi` automatically on Windows. If you see unresolved externals for Winsock functions, verify that you are building on Windows and that the Win32 SDK is installed (included with Visual Studio "Desktop development with C++").

## Clean Build

```bash
rm -rf build
mkdir build && cd build
cmake ..
make -j$(nproc)
```
