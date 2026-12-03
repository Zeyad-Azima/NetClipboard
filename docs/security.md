# Security

This document describes the security model of the Network ClipBoard Protocol: what it protects, how the cryptographic mechanisms work, and what its current limitations are.

---

## Threat Model

NCBP is designed for clipboard synchronization across trusted devices on a local area network. Its security model addresses the following threats:

**Protected against:**

- **Passive eavesdropping.** All traffic is encrypted with TLS 1.3 (AES-256-GCM). An attacker sniffing the LAN cannot read clipboard contents.
- **Unauthorized access.** Only clients that know the shared passphrase can authenticate. The passphrase is never sent over the wire; authentication uses an HMAC challenge-response.
- **Content tampering.** Every CLIP message includes a SHA-256 hash of its content. The receiver verifies integrity before writing to the clipboard.
- **Replay attacks on authentication.** Each HELLO contains a fresh random nonce. The HMAC is bound to that nonce, so a captured HELLO cannot be replayed.
- **Brute-force passphrase attacks.** The PSK is derived via PBKDF2 with 100,000 iterations, making offline brute-force expensive.

**Not protected against:**

- **Compromised devices.** If an attacker controls a device that knows the passphrase, they can read all clipboard traffic on the network. NCBP assumes all authenticated clients are trusted.
- **Server compromise.** The server sees all clipboard content in transit (it must read messages to relay them). NCBP does not provide end-to-end encryption between clients in the current version. Secret Send (designed but not yet implemented) will address client-to-client encryption for sensitive content.
- **Denial of service.** The server does not currently implement rate limiting or connection throttling. A malicious client could flood the server with messages.
- **Certificate trust.** The server uses self-signed TLS certificates by default. Clients do not pin or verify the certificate against a trusted CA, so a machine-in-the-middle attack is possible if the attacker can intercept the initial connection. See [Known Limitations](#known-limitations) below.

---

## Transport Encryption

All NCBP connections use TLS 1.3 with the following properties:

- **Protocol**: TLS 1.3 (minimum version enforced)
- **Cipher suite**: TLS_AES_256_GCM_SHA384
- **Key exchange**: ephemeral Diffie-Hellman (via TLS 1.3 key schedule)
- **Forward secrecy**: yes (ephemeral keys per session)

### Certificate Generation

When the server starts with TLS enabled (the default) and no certificate/key files are provided, it programmatically generates:

- A 2048-bit RSA private key
- A self-signed X.509 certificate valid for 365 days
- Subject: `CN=NCBP Server`

This is done entirely in C using OpenSSL's `EVP_PKEY`, `X509`, and `X509_NAME` APIs. No shell commands are executed.

Custom certificates can be provided via the `--cert` and `--key` server flags. This is recommended for production deployments where certificate pinning or CA-signed certificates are desired.

### Client TLS Behavior

Clients connect with certificate verification disabled by default (`SSL_CTX_set_verify` with `SSL_VERIFY_NONE`). This allows connection to servers using self-signed certificates without manual certificate installation.

For higher security, users should:
1. Generate a CA-signed certificate for the server.
2. Distribute the CA certificate to clients.
3. Enable certificate verification on the client side.

---

## Authentication

NCBP uses a pre-shared key model. All clients and the server derive the same key from a shared passphrase.

![Cryptographic Operations](diagrams/crypto_flow.png)

### PSK Derivation

The passphrase is converted to a 256-bit key using PBKDF2:

```
PSK = PBKDF2-HMAC-SHA256(
    password   = passphrase,
    salt       = "NCBP-v1-salt" (11 bytes, fixed),
    iterations = 100,000,
    dklen      = 32 bytes
)
```

The fixed salt ensures that the same passphrase always produces the same PSK across all clients, which is required for the authentication scheme to work. The high iteration count (100,000) makes offline dictionary attacks costly.

### Challenge-Response

![Authentication Sequence](diagrams/auth_sequence.png)

Authentication happens during the HELLO/WELCOME exchange:

1. The client generates a 16-byte random nonce using `RAND_bytes()` (OpenSSL's cryptographic RNG).
2. The client computes `auth_hash = HMAC-SHA256(PSK, nonce)`.
3. The client sends the nonce and auth_hash in the HELLO message along with its device name and device ID.
4. The server independently derives the PSK from the same passphrase, computes the expected HMAC, and compares using `CRYPTO_memcmp()`.
5. If the hashes match, the server responds with WELCOME. If not, it sends an ERROR with code `AUTH_FAILED` and closes the connection.

### Constant-Time Comparison

The HMAC comparison uses OpenSSL's `CRYPTO_memcmp()`, which runs in constant time regardless of where the first byte difference occurs. This prevents timing attacks that could leak information about the PSK.

---

## Content Integrity

Every CLIP message includes a SHA-256 hash of its content:

```
CLIP payload:
  content_type   (1 byte)   -- 0x01 for text/plain
  content_hash   (32 bytes) -- SHA-256(content)
  content_length (4 bytes)  -- length of content
  content        (variable) -- the clipboard text
  [targets]      (optional) -- target device IDs
```

The server and receiving clients can verify that the content was not corrupted in transit by recomputing the hash and comparing. This provides an integrity check independent of TLS (defense in depth).

---

## Clipboard Security

NCBP takes the following precautions with clipboard data:

- **No disk logging.** Clipboard content is never written to log files. The log system records events (connected, disconnected, clip sent/received with byte count) but never the content itself.
- **In-memory only.** Clipboard text exists in memory only for the duration of message processing. The server does not store clipboard history.
- **Hash-based change detection.** The client detects clipboard changes by comparing SHA-256 hashes, not by storing previous clipboard contents. Only the 32-byte hash is retained between polling cycles.

Clipboard content does pass through the server's memory during relay. For scenarios where the server should not see the content, the planned Secret Send feature will provide end-to-end encryption.

---

## Targeted Sending

NCBP supports sending clipboard content to specific peers rather than broadcasting to all connected clients.

### Server-Side Enforcement

When a CLIP message includes a target list (device IDs appended after the content), the server routes the CLIP_NOTIFY only to those specific targets. Non-targeted peers never receive the message -- the filtering happens at the server, not the client. This means:

- An untargeted peer cannot see the message even if it is monitoring the connection.
- The server enforces the target list; a client cannot override another client's targeting.
- If no targets are specified, the message is broadcast to all peers (backward compatible).

### Backward Compatibility

The target list is an optional extension appended after the content in the CLIP payload. Older clients that do not understand targeting simply stop reading after `content_length` bytes and ignore the trailing data.

---

## Receive-From Filtering

Clients can configure a recv-from filter: a list of peer names from which they accept clipboard content. When a CLIP_NOTIFY arrives, the client checks the source device ID against its peer list to resolve the sender's name, then checks whether that name is in the recv-from list.

This is **client-side filtering only**. The server still sends the message; the client discards it. This is appropriate because:

- The recv-from filter is a user preference, not a security boundary.
- The server cannot know which messages a client wants without the client telling it (which would add protocol complexity).
- The TLS layer already protects the message in transit; the client simply chooses not to act on it.

---

## Secret Send (Planned)

Secret Send is designed in the protocol specification (RFC, message types 0x0B-0x0D) but not yet implemented in code. It provides true end-to-end encryption for sensitive content such as credentials or private messages.

### Design Overview

![Secret Send — End-to-End Encrypted](diagrams/secret_send.png)

Key properties of the design:

- **X25519 key exchange**: ephemeral keys per message, providing forward secrecy.
- **HKDF-SHA256 key derivation**: binds the encryption key to both sender and recipient device IDs.
- **AES-256-GCM encryption**: authenticated encryption with 128-bit auth tag.
- **Server-opaque**: the server relays the encrypted message without being able to read it.
- **Optional flags**: BURN_AFTER_READ (auto-delete after first read), REQUIRE_ACK (sender gets delivery confirmation), HIGH_SENSITIVITY (recipient UI should mask content).

---

## Best Practices

### Choosing a Passphrase

The passphrase is the foundation of NCBP's security. Recommendations:

- Use at least 16 characters with mixed case, numbers, and symbols.
- Do not reuse a passphrase from another service.
- Change the passphrase periodically, especially if a device that knew it is lost or decommissioned.
- Distribute the passphrase out-of-band (in person, via an encrypted messenger) rather than over the same network NCBP will run on.

### Network Segmentation

NCBP is designed for trusted local networks. For additional security:

- Run NCBP on a dedicated VLAN or subnet, isolated from untrusted devices.
- Use firewall rules to restrict port 31337 to known device IPs.
- Do not expose the NCBP server port to the public internet.

### Certificate Pinning

For environments where machine-in-the-middle attacks are a concern:

1. Generate a long-lived CA certificate.
2. Sign the server's TLS certificate with that CA.
3. Install the CA certificate on each client device.
4. Enable certificate verification in the client.

This eliminates the trust-on-first-use weakness of self-signed certificates.

---

## Known Limitations

The following security limitations exist in the current implementation:

| Limitation | Impact | Planned Fix |
|-----------|--------|-------------|
| Self-signed certificates by default | Vulnerable to MITM on first connection | Support CA-signed certs and pinning |
| No authentication rate limiting | Brute-force possible if attacker has network access | Phase 1 roadmap: rate limiting |
| No session key rotation | Long-lived TLS sessions use the same key material | Phase 2: periodic renegotiation |
| Server sees all content | Server operator can read clipboard data | Phase 3: Secret Send (E2E encryption) |
| No client certificate auth | Only passphrase-based auth; no per-device identity | Phase 7: mutual TLS with client certs |
| Fixed PBKDF2 salt | Different deployments derive the same PSK from the same passphrase | Future: configurable salt |
| No clipboard memory scrubbing | Clipboard content may remain in process memory after use | Phase 1: secure memory clearing |

These limitations are tracked in the project [ROADMAP.md](../ROADMAP.md) with planned fixes across development phases.
