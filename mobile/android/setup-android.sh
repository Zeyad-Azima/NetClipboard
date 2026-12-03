#!/bin/bash
set -e

echo "=================================="
echo "  NCBP Android — OpenSSL Setup"
echo "=================================="
echo ""

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
OPENSSL_DIR="$SCRIPT_DIR/openssl"

if [ -d "$OPENSSL_DIR/include/openssl" ] && [ -f "$OPENSSL_DIR/lib/arm64-v8a/libssl.a" ]; then
    echo "OpenSSL already set up at $OPENSSL_DIR"
    echo "Ready to build in Android Studio."
    exit 0
fi

echo "The Android NDK build needs prebuilt OpenSSL static libraries."
echo ""
echo "Options:"
echo "  1. Download prebuilt (fastest)"
echo "  2. Build from source (requires Android NDK in PATH)"
echo ""
read -p "Choose [1/2]: " choice

mkdir -p "$OPENSSL_DIR"

if [ "$choice" = "2" ]; then
    echo ""
    echo "Building OpenSSL for Android from source..."
    echo "This requires ANDROID_NDK_HOME to be set."
    echo ""

    if [ -z "$ANDROID_NDK_HOME" ]; then
        echo "ERROR: ANDROID_NDK_HOME not set."
        echo "Set it to your NDK path, e.g.:"
        echo "  export ANDROID_NDK_HOME=~/Android/Sdk/ndk/25.2.9519653"
        exit 1
    fi

    OPENSSL_VERSION="3.2.0"
    BUILD_TMP=$(mktemp -d)
    cd "$BUILD_TMP"

    echo "Downloading OpenSSL $OPENSSL_VERSION..."
    curl -sL "https://www.openssl.org/source/openssl-${OPENSSL_VERSION}.tar.gz" -o openssl.tar.gz
    tar xzf openssl.tar.gz
    cd "openssl-${OPENSSL_VERSION}"

    for ABI in arm64-v8a armeabi-v7a x86_64; do
        echo "Building for $ABI..."

        case $ABI in
            arm64-v8a)   TARGET="android-arm64"   ;;
            armeabi-v7a) TARGET="android-arm"      ;;
            x86_64)      TARGET="android-x86_64"   ;;
        esac

        export PATH="$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin:$PATH"
        export ANDROID_API=26

        ./Configure "$TARGET" \
            -D__ANDROID_API__=$ANDROID_API \
            --prefix="$OPENSSL_DIR/build-$ABI" \
            no-shared no-tests no-ui-console 2>/dev/null

        make -j"$(nproc)" 2>/dev/null
        make install_sw 2>/dev/null
        make clean 2>/dev/null

        mkdir -p "$OPENSSL_DIR/lib/$ABI"
        cp "$OPENSSL_DIR/build-$ABI/lib/libssl.a" "$OPENSSL_DIR/lib/$ABI/"
        cp "$OPENSSL_DIR/build-$ABI/lib/libcrypto.a" "$OPENSSL_DIR/lib/$ABI/"
    done

    cp -r "$OPENSSL_DIR/build-arm64-v8a/include" "$OPENSSL_DIR/"

    rm -rf "$BUILD_TMP"
    rm -rf "$OPENSSL_DIR"/build-*

else
    echo ""
    echo "To use prebuilt OpenSSL, download from one of these sources:"
    echo ""
    echo "  https://github.com/nicennnnnnnlee/openssl-cmake-android/releases"
    echo "  https://github.com/nicennnnnnnlee/openssl-android-build/releases"
    echo ""
    echo "Then place the files in this layout:"
    echo ""
    echo "  $OPENSSL_DIR/"
    echo "    include/"
    echo "      openssl/"
    echo "        ssl.h, crypto.h, ..."
    echo "    lib/"
    echo "      arm64-v8a/"
    echo "        libssl.a"
    echo "        libcrypto.a"
    echo "      armeabi-v7a/"
    echo "        libssl.a"
    echo "        libcrypto.a"
    echo "      x86_64/"
    echo "        libssl.a"
    echo "        libcrypto.a"
    echo ""
    echo "After placing the files, open the project in Android Studio and build."
    exit 0
fi

echo ""
echo "=================================="
echo "  OpenSSL setup complete!"
echo "=================================="
echo ""
echo "Directory: $OPENSSL_DIR/"
ls -R "$OPENSSL_DIR/lib/" 2>/dev/null
echo ""
echo "Next steps:"
echo "  1. Open mobile/android/ in Android Studio"
echo "  2. Sync Gradle"
echo "  3. Build & Run on device/emulator"
