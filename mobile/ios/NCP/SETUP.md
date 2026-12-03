# NCBP Client — iOS Build Setup

## Prerequisites

- Xcode 15+ (macOS Sonoma or later recommended)
- iOS 16+ deployment target
- OpenSSL compiled for iOS (see below)

## Step 1: Create the Xcode Project

1. Open Xcode → File → New → Project
2. Choose **iOS → App**
3. Product Name: `NCBP`
4. Interface: **SwiftUI**
5. Language: **Swift**
6. Save into `mobile/ios/` (replace the generated folder)

## Step 2: Add the C Source Files

1. In Xcode, right-click the NCBP target → **Add Files to "NCBP"**
2. Navigate to the repo root `src/` directory
3. Select these files (add as references, not copy):
   - `protocol.c`
   - `message.c`
   - `crypto.c`
   - `io.c`
   - `client.c`
   - `clipboard.c`
   - `discovery.c`
   - `log.c`
4. Ensure they are added to the **NCBP** target

## Step 3: Configure Header Search Paths

1. Select the NCBP target → Build Settings
2. Search for **Header Search Paths**
3. Add: `$(SRCROOT)/../../../include` (recursive)
4. This resolves to the repo's `include/` directory containing `ncbp/*.h`

## Step 4: Set the Bridging Header

1. Build Settings → search **Objective-C Bridging Header**
2. Set to: `NCBP/Bridge/ncbp-Bridging-Header.h`
3. The bridging header is already provided in the project

## Step 5: OpenSSL for iOS

Option A — Build from source:
```bash
git clone https://github.com/nicklama/openssl-apple.git
cd openssl-apple
./build-libssl.sh --targets="ios64-xcrun"
```

Option B — CocoaPods:
```ruby
# Podfile
target 'NCBP' do
  pod 'OpenSSL-Universal', '~> 3.1'
end
```

Option C — Swift Package Manager:
Add `https://github.com/nicklama/openssl-apple` as a package dependency.

After installing, add to Build Settings:
- **Header Search Paths**: path to OpenSSL `include/`
- **Library Search Paths**: path to OpenSSL `lib/`
- **Other Linker Flags**: `-lssl -lcrypto`

## Step 6: Link Required Frameworks

In the target's General → Frameworks, Libraries, and Embedded Content, add:
- `Security.framework`
- `Network.framework`

## Step 7: Build and Run

1. Select an iOS Simulator or connected device
2. Cmd+R to build and run
3. The app should launch with the dark-themed NCBP Client UI

## Notes

- The clipboard monitoring uses `UIPasteboard.general` which works on device but has restrictions on iOS 16+ (paste permission dialog)
- mDNS discovery uses `Network.framework` NWBrowser on iOS for Bonjour service browsing
- TLS is handled by OpenSSL (same as desktop) for protocol compatibility, not Apple's native TLS
- The C code compiles with the standard Apple Clang; no special flags needed beyond the header paths
