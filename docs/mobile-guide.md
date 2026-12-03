# Mobile Apps Guide

NCBP provides native mobile clients for Android and iOS. Both apps use the same C core library (libncbp) as the desktop client, compiled for ARM architectures with a thin native UI wrapper. The user interface matches the desktop GTK application's dark theme and card-based layout.

---

## Overview

The mobile apps are full NCBP clients. They connect to any NCBP server, authenticate with the same PSK, and can send and receive clipboard content alongside desktop clients. The mobile apps provide:

- Server connection with host, port, passphrase, device name, and TLS toggle
- Mode selection (send + receive, send only, receive only)
- Per-peer send-to and receive-from filtering with checkboxes
- Manual text entry and send
- Clipboard history with timestamps and source device names
- Real-time event log

Both apps share the same dark color palette as the desktop GUI: deep dark background (#0C111B), card surfaces (#141B2D), purple/indigo accent colors, and green monospace log text.

---

## Android

### Prerequisites

- Android Studio Hedgehog (2023.1) or later
- Android NDK r25 or later (install via SDK Manager > SDK Tools > NDK)
- CMake 3.22+ (install via SDK Manager > SDK Tools > CMake)
- A device or emulator running Android 8.0 (API 26) or later

### OpenSSL Setup

The NDK build requires prebuilt OpenSSL static libraries for Android. The expected directory structure:

```
mobile/android/openssl/
  include/
    openssl/
      ssl.h
      crypto.h
      ...
  lib/
    arm64-v8a/
      libssl.a
      libcrypto.a
    armeabi-v7a/
      libssl.a
      libcrypto.a
    x86_64/
      libssl.a
      libcrypto.a
```

**Where to get prebuilt OpenSSL for Android:**

1. **Build from source** using the OpenSSL `Configure` script with Android NDK toolchain. The OpenSSL wiki documents this process under "Android."
2. **Use a prebuilt distribution** such as the `pref/openssl-android` GitHub releases or `niclas68/openssl-build` which provide per-ABI static libraries.
3. **Use vcpkg** with the Android triplet: `vcpkg install openssl:arm64-android`.

The JNI CMakeLists.txt (`app/src/main/jni/CMakeLists.txt`) references these paths. Adjust them if your directory layout differs.

### Building

1. Open `mobile/android/` in Android Studio as an existing project.
2. Android Studio detects the Gradle build files and begins sync.
3. If prompted, install the required SDK, NDK, or CMake versions.
4. Place the OpenSSL prebuilt libraries in `mobile/android/openssl/` as described above.
5. Select a build variant (debug or release) and target device/emulator.
6. Click **Build > Make Project** or press Ctrl+F9.

The build compiles all NCBP C sources via the NDK, links OpenSSL, and produces `libncbp_jni.so` for each target ABI.

### Using the App

**Connection screen:**

Enter the server's IP address, port (default 31337), passphrase, and your device name. Toggle TLS on or off. Press **Connect**.

**Mode selection:**

Tap the segmented control to switch between Send + Receive, Send Only, and Receive Only. The mode takes effect immediately.

**Peer list:**

Connected peers appear in a table with two checkbox columns: Send To and Recv From. Toggle individual checkboxes to filter which peers you send to or receive from. When all boxes in a column are checked, it means "no filter" (broadcast to all / accept from all).

**Sending text:**

Type text in the send field and press Send or the return key. The text is sent as clipboard content to all targeted peers.

**Clipboard history:**

Received clips appear in the history panel with the source device name and timestamp.

**Event log:**

Connection events, peer joins/leaves, and errors appear in the green monospace log panel at the bottom.

### Permissions

The app requires:

- `android.permission.INTERNET` -- for TCP connections to the NCBP server
- `android:usesCleartextTraffic="true"` in the network security config (for `--no-tls` testing on local networks)

No clipboard access permission is needed on Android; the app sends and receives text manually through the UI rather than monitoring the system clipboard.

---

## iOS

### Prerequisites

- macOS 13 (Ventura) or later
- Xcode 15 or later
- An Apple Developer account (for device deployment; not needed for Simulator)
- OpenSSL built for iOS (see below)

### Project Setup

The iOS app does not ship an Xcode project file (`.xcodeproj`) because these are machine-generated. Instead, follow the step-by-step instructions in `mobile/ios/NCBP/SETUP.md`:

1. Create a new Xcode project: iOS > App > SwiftUI > "NCBP".
2. Add the C source files from `src/` to the Xcode target (protocol.c, message.c, crypto.c, io.c, client.c, clipboard.c, discovery.c, log.c, plus Bridge/NcbpBridgeHelpers.c).
3. Set the header search path to include `../../include/` (the NCBP headers).
4. Set the Objective-C bridging header to `NCBP/Bridge/ncbp-Bridging-Header.h`.
5. Add the Swift and SwiftUI files from `NCBP/Views/` and `NCBP/Bridge/NcpWrapper.swift`.
6. Link OpenSSL (see below).
7. Add the `NCBP/Info.plist` entries for local network access.

### OpenSSL for iOS

Options for providing OpenSSL on iOS:

1. **CocoaPods:** Add `pod 'OpenSSL-Universal'` to a Podfile.
2. **Swift Package Manager:** Use the `nicklockwood/iVersion` or similar SPM-compatible OpenSSL wrapper.
3. **Build from source:** Cross-compile OpenSSL for `arm64-apple-ios` using the iOS SDK.
4. **XCFramework:** Download a prebuilt `OpenSSL.xcframework` and drag it into Xcode.

The bridging header includes `<openssl/ssl.h>`, `<openssl/evp.h>`, and related headers. Ensure they are on the header search path.

### Building

1. Open the Xcode project.
2. Select the "NCBP" scheme and your target device (or a Simulator).
3. Press Cmd+B to build, or Cmd+R to build and run.

For Simulator builds, you need OpenSSL compiled for `x86_64-apple-ios-simulator` or `arm64-apple-ios-simulator` (Apple Silicon Macs).

### Using the App

The iOS interface matches the Android app feature-for-feature:

- **Connection:** Enter server address, port, passphrase, device name. Toggle TLS. Tap Connect.
- **Mode:** Segmented picker for Send + Receive / Send Only / Receive Only.
- **Peers:** Each peer has Send To and Recv From toggles.
- **Send:** Text field with Send button.
- **History:** Scrollable list of received clips with source and timestamp.
- **Log:** Green monospace event log.

### Permissions

The app declares these in `Info.plist`:

- `NSLocalNetworkUsageDescription` -- explains why the app accesses the local network (NCBP server connection and mDNS discovery).
- `NSBonjourServices` -- declares `_ncbp._tcp` for mDNS service discovery.

iOS prompts the user to allow local network access on first launch. The app cannot connect until permission is granted.

---

## Tips

### Running the server for mobile testing

Start the server on a machine on the same Wi-Fi network as your mobile device:

```bash
./ncbp-server -k "test-pass" -v
```

Note the machine's local IP address (e.g., `192.168.1.100`). Enter this address in the mobile app's server field.

### Testing with Android Emulator

The Android emulator uses a virtual network. To reach a server running on the host machine, use the special address `10.0.2.2` instead of `127.0.0.1`:

- Server field: `10.0.2.2`
- Port: `31337`

### Testing with iOS Simulator

The iOS Simulator shares the host machine's network stack. Use `127.0.0.1` to reach a server running on the same Mac.

### Connecting mobile and desktop clients together

All clients -- desktop CLI, desktop GUI, Android, and iOS -- use the same NCBP protocol and can connect to the same server simultaneously. Use the same passphrase on all devices. Each device appears in every other device's peer list by its device name.

### Firewall considerations

Ensure your firewall allows incoming TCP connections on port 31337 (or your custom port) on the server machine. On Linux:

```bash
sudo ufw allow 31337/tcp
```

For mDNS discovery, UDP port 5353 must also be open for multicast traffic.
