# Installation

This guide covers everything needed to build and install NCBP on Linux, macOS, and Windows.

---

## Prerequisites

| Dependency | Minimum Version | Purpose |
|---|---|---|
| C compiler | GCC 7+ / Clang 6+ / MSVC 2019+ | C11 standard required |
| CMake | 3.16+ | Build system |
| OpenSSL | 1.1.1+ | TLS 1.3, PBKDF2, HMAC-SHA256, X509 cert generation |
| pthreads | (system) | Threading — Linux/macOS only (Windows uses Win32 threads) |
| pkg-config | any | Used to detect optional GTK3 (Linux/macOS only) |

**Optional:**

| Dependency | Purpose |
|---|---|
| GTK 3.x development headers | Desktop GUI applications (`ncbp-server-gui`, `ncbp-client-gui`) |
| Clipboard tool | System clipboard integration (see [Clipboard Tools](#clipboard-tools) below) |

---

## Platform-Specific Setup

### Debian / Ubuntu

```bash
sudo apt update
sudo apt install build-essential cmake libssl-dev pkg-config
```

For the GTK3 desktop GUI (optional):

```bash
sudo apt install libgtk-3-dev
```

For clipboard integration:

```bash
# X11
sudo apt install xclip
# or
sudo apt install xsel

# Wayland
sudo apt install wl-clipboard
```

### Arch Linux

```bash
sudo pacman -S base-devel cmake openssl pkgconf
```

For the GTK3 desktop GUI (optional):

```bash
sudo pacman -S gtk3
```

For clipboard integration:

```bash
# X11
sudo pacman -S xclip
# or
sudo pacman -S xsel

# Wayland
sudo pacman -S wl-clipboard
```

### Fedora / RHEL / CentOS

```bash
sudo dnf groupinstall "Development Tools"
sudo dnf install cmake openssl-devel pkgconfig
```

For the GTK3 desktop GUI (optional):

```bash
sudo dnf install gtk3-devel
```

For clipboard integration:

```bash
# X11
sudo dnf install xclip
# or
sudo dnf install xsel

# Wayland
sudo dnf install wl-clipboard
```

### macOS

Using [Homebrew](https://brew.sh/):

```bash
brew install cmake openssl pkg-config
```

macOS includes `pbcopy` and `pbpaste` by default, so no additional clipboard tools are needed.

For the GTK3 desktop GUI (optional):

```bash
brew install gtk+3
```

**Note:** When building on macOS, CMake may not find the Homebrew OpenSSL automatically. If the build fails to locate OpenSSL, pass its path explicitly:

```bash
cmake .. -DOPENSSL_ROOT_DIR=$(brew --prefix openssl)
```

### Windows (MSVC)

1. Install [Visual Studio 2019+](https://visualstudio.microsoft.com/) with the "Desktop development with C++" workload
2. Install [CMake](https://cmake.org/download/) 3.16 or later
3. Install OpenSSL:
   - **vcpkg (recommended):** `vcpkg install openssl:x64-windows`
   - **Manual:** [Shining Light installer](https://slproweb.com/products/Win32OpenSSL.html)

```cmd
mkdir build && cd build

:: With vcpkg
cmake .. -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake

:: Or with manually installed OpenSSL
cmake .. -DOPENSSL_ROOT_DIR=C:/OpenSSL-Win64

cmake --build . --config Release
```

### Windows (MSYS2 / MinGW)

Install [MSYS2](https://www.msys2.org/), then in the MSYS2 MinGW 64-bit shell:

```bash
pacman -S mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-openssl
mkdir build && cd build
cmake .. -G "MinGW Makefiles"
mingw32-make -j$(nproc)
```

**Note:** On Windows, the build automatically links `ws2_32` and `iphlpapi`. A bundled `getopt_long` implementation is included since MSVC does not ship `<getopt.h>`. Clipboard access uses the native Win32 API (`OpenClipboard`/`GetClipboardData`) and requires no additional tools. The GTK3 GUI is not available on Windows; use the CLI binaries.

---

## Clipboard Tools

NCBP monitors and sets the system clipboard to synchronize content between devices. It supports several clipboard backends and auto-detects which one is available at runtime.

| Platform | Tool | Protocol | Read Command | Write Command |
|---|---|---|---|---|
| Linux | `xclip` | X11 | `xclip -selection clipboard -o` | `xclip -selection clipboard` |
| Linux | `xsel` | X11 | `xsel --clipboard --output` | `xsel --clipboard --input` |
| Linux | `wl-clipboard` | Wayland | `wl-paste` | `wl-copy` |
| macOS | (built-in) | Cocoa | `pbpaste` | `pbcopy` |
| Windows | (built-in) | Win32 | `OpenClipboard` / `GetClipboardData` | `SetClipboardData` |

On Linux, install at least one clipboard tool for your display server. On macOS and Windows, clipboard access is built in and requires no additional tools. If no clipboard backend is available, NCBP will still work in interactive mode (manual text input) but will not monitor or set the system clipboard.

To verify your clipboard tool works:

```bash
# Copy a test string
echo "test" | xclip -selection clipboard

# Read it back
xclip -selection clipboard -o
```

---

## Building from Source

Clone or download the repository, then:

```bash
cd NetClipboard
mkdir build && cd build
cmake ..
make -j$(nproc)
```

If GTK3 development headers are installed, CMake will detect them automatically and build the GUI binaries. You will see one of these lines in the CMake output:

```
-- GTK3 found — building GUI applications
-- GTK3 not found — GUI applications will not be built
```

### Build Output

After a successful build, the `build/` directory contains:

| Binary | Description |
|---|---|
| `libncbp.a` | Static library — the NCBP protocol implementation |
| `ncbp-server` | Command-line relay server |
| `ncbp-client` | Command-line client |
| `ncbp-server-gui` | GTK3 desktop server application (if GTK3 is available) |
| `ncbp-client-gui` | GTK3 desktop client application (if GTK3 is available) |
| `ncbp-tests` | Test suite binary |

### Install System-Wide (Optional)

```bash
sudo make install
```

This installs:
- `ncbp-server` and `ncbp-client` to `/usr/local/bin/`
- `libncbp.a` to `/usr/local/lib/`
- Headers to `/usr/local/include/ncbp/`

If the GUI binaries were built, they are also installed to `/usr/local/bin/`.

---

## Verifying the Installation

Run the test suite to confirm everything is working:

```bash
cd build
./ncbp-tests
```

Expected output:

```
[test_header_pack_unpack] PASS
[test_header_magic_validation] PASS
[test_psk_derivation] PASS
...

==============
Results: 22/22 passed
```

All 22 tests must pass. If any test fails, check that OpenSSL is correctly installed and that you are using a supported version (1.1.1 or later).

You can also run the tests through CTest:

```bash
ctest --verbose
```

### Quick Smoke Test

Verify the binaries run correctly:

```bash
# Server should print help and exit
./ncbp-server --help

# Client should print help and exit
./ncbp-client --help
```

---

## Uninstalling

If you used `make install`:

```bash
sudo rm /usr/local/bin/ncbp-server /usr/local/bin/ncbp-client
sudo rm /usr/local/bin/ncbp-server-gui /usr/local/bin/ncbp-client-gui  # if installed
sudo rm /usr/local/lib/libncbp.a
sudo rm -rf /usr/local/include/ncbp/
```

---

## Next Steps

- [Quick Start](quickstart.md) — Get a clipboard sync session running in five minutes
- [Server Guide](server-guide.md) — Server configuration and deployment
- [Client Guide](client-guide.md) — Client modes, peer filtering, interactive commands
