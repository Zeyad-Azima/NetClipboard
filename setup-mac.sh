#!/bin/bash
set -e

echo "=================================="
echo "  NCBP - Network ClipBoard Protocol"
echo "  macOS Setup & Build Script"
echo "=================================="
echo ""

# Check macOS
if [[ "$(uname)" != "Darwin" ]]; then
    echo "ERROR: This script is for macOS only."
    exit 1
fi

# Check/install Homebrew
if ! command -v brew &>/dev/null; then
    echo "[1/4] Installing Homebrew..."
    /bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"
    if [[ -f /opt/homebrew/bin/brew ]]; then
        eval "$(/opt/homebrew/bin/brew shellenv)"
    fi
else
    echo "[1/4] Homebrew found."
fi

# Install dependencies
echo "[2/4] Installing dependencies (cmake, openssl)..."
brew install cmake openssl@3 2>/dev/null || true

OPENSSL_DIR=$(brew --prefix openssl@3)
echo "  OpenSSL at: $OPENSSL_DIR"

# Optional GTK3
read -p "Install GTK3 for desktop GUI? (y/N): " install_gtk
if [[ "$install_gtk" =~ ^[Yy]$ ]]; then
    echo "  Installing GTK3 (this may take a few minutes)..."
    brew install gtk+3 2>/dev/null || true
fi

# Build
echo "[3/4] Building NCBP..."
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
cd "$SCRIPT_DIR"
mkdir -p build && cd build
cmake .. -DOPENSSL_ROOT_DIR="$OPENSSL_DIR" -DCMAKE_BUILD_TYPE=Release
make -j"$(sysctl -n hw.ncpu)"

echo ""
echo "[4/4] Running tests..."
./ncbp-tests
echo ""

echo "=================================="
echo "  Build complete!"
echo "=================================="
echo ""
echo "Binaries in: $SCRIPT_DIR/build/"
echo ""
echo "  Server:  ./build/ncbp-server -k \"your-passphrase\" -v"
echo "  Client:  ./build/ncbp-client <server-ip> -k \"your-passphrase\" -n \"$(hostname -s)\" -i"
echo "  Discover: ./build/ncbp-client --discover -k \"your-passphrase\" -i"
echo ""

if [[ -f ./ncbp-server-gui ]]; then
    echo "  Server GUI:  ./build/ncbp-server-gui"
    echo "  Client GUI:  ./build/ncbp-client-gui"
    echo ""
fi

echo "Quick test (localhost):"
echo "  Terminal 1:  ./build/ncbp-server -k test123 -v"
echo "  Terminal 2:  ./build/ncbp-client 127.0.0.1 -k test123 -n Mac-A -i -v"
echo "  Terminal 3:  ./build/ncbp-client 127.0.0.1 -k test123 -n Mac-B -i -v"
echo ""
echo "Then type text in any client terminal to sync clipboards."
echo ""

read -p "Start server now? (y/N): " start_server
if [[ "$start_server" =~ ^[Yy]$ ]]; then
    read -p "Passphrase [netclipboard]: " pass
    pass="${pass:-netclipboard}"
    echo "Starting NCBP server on port 31337..."
    ./ncbp-server -k "$pass" -v
fi
