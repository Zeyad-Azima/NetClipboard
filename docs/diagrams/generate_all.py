#!/usr/bin/env python3 -I
"""Generate all NCBP documentation diagrams as PNG files."""

import subprocess
import os
import textwrap

OUTDIR = os.path.dirname(os.path.abspath(__file__))

def render_dot(name, dot_src):
    dot_path = os.path.join(OUTDIR, f"{name}.dot")
    png_path = os.path.join(OUTDIR, f"{name}.png")
    with open(dot_path, "w") as f:
        f.write(dot_src)
    subprocess.run(["dot", "-Tpng", "-Gdpi=150", dot_path, "-o", png_path], check=True)
    os.remove(dot_path)
    print(f"  {name}.png")


# ============================================================
# 1. High-level architecture
# ============================================================
render_dot("architecture_overview", textwrap.dedent("""\
    digraph G {
        bgcolor="#0c111b"
        rankdir=LR
        node [shape=box, style="filled,rounded", fontname="Helvetica", fontsize=12,
              fillcolor="#141b2d", color="#1e2a42", fontcolor="#e2e8f0", penwidth=1.5]
        edge [color="#6366f1", fontcolor="#94a3b8", fontname="Helvetica", fontsize=10, penwidth=1.5]

        subgraph cluster_clients {
            label="LAN Devices" labeljust=l fontname="Helvetica" fontsize=11
            fontcolor="#64748b" color="#1e2a42" style="dashed,rounded" bgcolor="#0f1629"

            A [label="Client A\\n(Laptop)", fillcolor="#1e2a42"]
            B [label="Client B\\n(Desktop)", fillcolor="#1e2a42"]
            C [label="Client C\\n(Phone)", fillcolor="#1e2a42"]
        }

        S [label="NCBP Server\\n(Relay)", fillcolor="#6366f1", fontcolor="white", shape=octagon]

        A -> S [label="  CLIP  ", dir=both]
        B -> S [label="  CLIP  ", dir=both]
        C -> S [label="  CLIP  ", dir=both]

        label="NCBP Architecture — Client-Server Relay Model"
        labelloc=t fontname="Helvetica Bold" fontsize=14 fontcolor="#e2e8f0"
    }
"""))

# ============================================================
# 2. Connection & authentication sequence
# ============================================================
render_dot("auth_sequence", textwrap.dedent("""\
    digraph G {
        bgcolor="#0c111b"
        rankdir=TB
        node [shape=box, style="filled,rounded", fontname="Helvetica", fontsize=11,
              fillcolor="#141b2d", color="#1e2a42", fontcolor="#e2e8f0", penwidth=1.5]
        edge [color="#8b5cf6", fontcolor="#94a3b8", fontname="Helvetica", fontsize=10, penwidth=1.5]

        subgraph cluster_seq {
            label="" color="transparent"

            c1 [label="Client", fillcolor="#8b5cf6", fontcolor="white", shape=ellipse]
            s1 [label="Server", fillcolor="#6366f1", fontcolor="white", shape=ellipse]

            step1 [label="1. TCP Connect", fillcolor="#1e2a42"]
            step2 [label="2. TLS 1.3 Handshake\\n(AES-256-GCM)", fillcolor="#1e2a42"]
            step3 [label="3. HELLO\\ndevice_id + name +\\nHMAC-SHA256(PSK, nonce)", fillcolor="#22543d", fontcolor="#6ee7b7"]
            step4 [label="4. Server verifies HMAC\\n(constant-time compare)", fillcolor="#1e2a42"]
            step5 [label="5. WELCOME\\nsession_id + peer_list", fillcolor="#22543d", fontcolor="#6ee7b7"]
            step6 [label="6. PEER_JOIN broadcast\\nto all existing clients", fillcolor="#1e2a42"]
            step7 [label="Session Active", fillcolor="#065f46", fontcolor="#6ee7b7", shape=ellipse]

            c1 -> step1 -> step2 -> step3 [color="#8b5cf6"]
            step3 -> s1 [label="  Client -> Server  ", color="#8b5cf6"]
            s1 -> step4 -> step5 [color="#6366f1"]
            step5 -> c1 [label="  Server -> Client  ", color="#6366f1", style=dashed]
            step5 -> step6 -> step7 [color="#34d399"]
        }

        label="Authentication Sequence"
        labelloc=t fontname="Helvetica Bold" fontsize=14 fontcolor="#e2e8f0"
    }
"""))

# ============================================================
# 3. Clipboard sync flow
# ============================================================
render_dot("clip_sync_flow", textwrap.dedent("""\
    digraph G {
        bgcolor="#0c111b"
        rankdir=TB
        node [shape=box, style="filled,rounded", fontname="Helvetica", fontsize=11,
              fillcolor="#141b2d", color="#1e2a42", fontcolor="#e2e8f0", penwidth=1.5]
        edge [color="#22d3ee", fontcolor="#94a3b8", fontname="Helvetica", fontsize=10, penwidth=1.5]

        copy [label="1. User copies text\\non Client A", fillcolor="#1e2a42"]
        detect [label="2. Clipboard monitor\\ndetects change\\n(SHA-256 hash diff)", fillcolor="#1e2a42"]
        clip [label="3. Build CLIP message\\ntype + hash + content", fillcolor="#8b5cf6", fontcolor="white"]
        tls [label="4. Send over TLS\\n(encrypted on wire)", fillcolor="#1e2a42"]
        server [label="5. Server receives\\nparses targets", fillcolor="#6366f1", fontcolor="white"]

        subgraph cluster_target {
            label="Target Resolution" fontname="Helvetica" fontsize=10
            fontcolor="#64748b" color="#1e2a42" style="dashed,rounded" bgcolor="#0f1629"
            targeted [label="Has targets?\\nRoute to specific\\ndevice IDs only", fillcolor="#1e2a42"]
            broadcast [label="No targets?\\nBroadcast to\\nall peers", fillcolor="#1e2a42"]
        }

        notify [label="6. CLIP_NOTIFY\\nto recipients", fillcolor="#22543d", fontcolor="#6ee7b7"]
        verify [label="7. Recipients verify\\nSHA-256 hash", fillcolor="#1e2a42"]
        paste [label="8. Set system clipboard\\non each recipient", fillcolor="#34d399", fontcolor="#0c111b"]

        copy -> detect -> clip -> tls -> server
        server -> targeted [color="#f59e0b"]
        server -> broadcast [color="#22d3ee"]
        targeted -> notify [color="#f59e0b"]
        broadcast -> notify [color="#22d3ee"]
        notify -> verify -> paste

        label="Clipboard Sync Flow"
        labelloc=t fontname="Helvetica Bold" fontsize=14 fontcolor="#e2e8f0"
    }
"""))

# ============================================================
# 4. Binary header format
# ============================================================
render_dot("header_format", textwrap.dedent("""\
    digraph G {
        bgcolor="#0c111b"
        rankdir=TB
        node [shape=record, style=filled, fontname="Courier", fontsize=11,
              fillcolor="#141b2d", color="#1e2a42", fontcolor="#e2e8f0", penwidth=1.5]
        edge [style=invis]

        header [label=<
            <TABLE BORDER="0" CELLBORDER="1" CELLSPACING="0" CELLPADDING="8"
                   COLOR="#1e2a42" BGCOLOR="#141b2d">
                <TR>
                    <TD COLSPAN="4" BGCOLOR="#6366f1"><FONT COLOR="white"><B>NCBP Header — 36 bytes</B></FONT></TD>
                </TR>
                <TR>
                    <TD WIDTH="150" BGCOLOR="#1e2a42"><FONT COLOR="#94a3b8">Offset 0-1</FONT><BR/><FONT COLOR="#22d3ee"><B>Magic</B></FONT><BR/><FONT COLOR="#64748b">0x4E42 (2B)</FONT></TD>
                    <TD WIDTH="100" BGCOLOR="#1e2a42"><FONT COLOR="#94a3b8">Offset 2</FONT><BR/><FONT COLOR="#22d3ee"><B>Version</B></FONT><BR/><FONT COLOR="#64748b">0x01 (1B)</FONT></TD>
                    <TD WIDTH="100" BGCOLOR="#1e2a42"><FONT COLOR="#94a3b8">Offset 3</FONT><BR/><FONT COLOR="#22d3ee"><B>Type</B></FONT><BR/><FONT COLOR="#64748b">0x01-0x0D (1B)</FONT></TD>
                    <TD WIDTH="100" BGCOLOR="#1e2a42"><FONT COLOR="#94a3b8">Offset 4-5</FONT><BR/><FONT COLOR="#22d3ee"><B>Flags</B></FONT><BR/><FONT COLOR="#64748b">(2B)</FONT></TD>
                </TR>
                <TR>
                    <TD BGCOLOR="#1e2a42"><FONT COLOR="#94a3b8">Offset 6-7</FONT><BR/><FONT COLOR="#a78bfa"><B>Msg ID</B></FONT><BR/><FONT COLOR="#64748b">(2B)</FONT></TD>
                    <TD COLSPAN="3" BGCOLOR="#1e2a42"><FONT COLOR="#94a3b8">Offset 8-11</FONT><BR/><FONT COLOR="#a78bfa"><B>Payload Length</B></FONT><BR/><FONT COLOR="#64748b">uint32 big-endian (4B)</FONT></TD>
                </TR>
                <TR>
                    <TD COLSPAN="4" BGCOLOR="#1e2a42"><FONT COLOR="#94a3b8">Offset 12-19</FONT><BR/><FONT COLOR="#34d399"><B>Timestamp</B></FONT><BR/><FONT COLOR="#64748b">uint64 big-endian — milliseconds since epoch (8B)</FONT></TD>
                </TR>
                <TR>
                    <TD COLSPAN="4" BGCOLOR="#1e2a42"><FONT COLOR="#94a3b8">Offset 20-35</FONT><BR/><FONT COLOR="#f59e0b"><B>Device ID</B></FONT><BR/><FONT COLOR="#64748b">Random 128-bit identifier (16B)</FONT></TD>
                </TR>
                <TR>
                    <TD COLSPAN="4" BGCOLOR="#0c111b"><FONT COLOR="#94a3b8">Offset 36+</FONT><BR/><FONT COLOR="#e2e8f0"><B>Payload</B></FONT><BR/><FONT COLOR="#64748b">Variable length, up to 1 MiB</FONT></TD>
                </TR>
            </TABLE>
        >, shape=none, fillcolor="transparent"]

        label="NCBP Wire Format"
        labelloc=t fontname="Helvetica Bold" fontsize=14 fontcolor="#e2e8f0"
    }
"""))

# ============================================================
# 5. Module / library architecture
# ============================================================
render_dot("module_architecture", textwrap.dedent("""\
    digraph G {
        bgcolor="#0c111b"
        rankdir=BT
        node [shape=box, style="filled,rounded", fontname="Helvetica", fontsize=11,
              fillcolor="#141b2d", color="#1e2a42", fontcolor="#e2e8f0", penwidth=1.5]
        edge [color="#334155", penwidth=1.2]

        subgraph cluster_lib {
            label="libncbp.a" labeljust=l fontname="Helvetica Bold" fontsize=12
            fontcolor="#e2e8f0" color="#6366f1" style="rounded" bgcolor="#0f1629" penwidth=2

            protocol [label="protocol.c\\nHeader pack/unpack\\nTimestamps, Device IDs", fillcolor="#1e2a42"]
            message [label="message.c\\n10 message builders\\n6 parsers", fillcolor="#1e2a42"]
            crypto [label="crypto.c\\nPBKDF2, HMAC-SHA256\\nTLS contexts, X509", fillcolor="#1e2a42"]
            io [label="io.c\\nTCP + TLS I/O\\nMessage framing", fillcolor="#1e2a42"]
            clipboard [label="clipboard.c\\nxclip / xsel / wl-clipboard\\npbcopy / pbpaste", fillcolor="#1e2a42"]
            discovery [label="discovery.c\\nmDNS announce/browse\\nRaw multicast UDP", fillcolor="#1e2a42"]
            log [label="log.c\\nLevels, timestamps\\nStderr output", fillcolor="#1e2a42"]
            server [label="server.c\\nThread-per-client relay\\nAuth, broadcast, routing", fillcolor="#6366f1", fontcolor="white"]
            client [label="client.c\\nRecv thread + clip monitor\\nInteractive commands", fillcolor="#8b5cf6", fontcolor="white"]
        }

        message -> protocol
        io -> protocol
        io -> crypto
        server -> io
        server -> message
        server -> crypto
        client -> io
        client -> message
        client -> crypto
        client -> clipboard
        client -> discovery

        subgraph cluster_bins {
            label="Binaries" labeljust=l fontname="Helvetica Bold" fontsize=12
            fontcolor="#e2e8f0" color="#22d3ee" style="rounded" bgcolor="#0f1629" penwidth=2

            cli_srv [label="ncbp-server", fillcolor="#22543d", fontcolor="#6ee7b7"]
            cli_cli [label="ncbp-client", fillcolor="#22543d", fontcolor="#6ee7b7"]
            gui_srv [label="ncbp-server-gui\\n(GTK3)", fillcolor="#22543d", fontcolor="#6ee7b7"]
            gui_cli [label="ncbp-client-gui\\n(GTK3)", fillcolor="#22543d", fontcolor="#6ee7b7"]
            android [label="Android App\\n(JNI)", fillcolor="#22543d", fontcolor="#6ee7b7"]
            ios [label="iOS App\\n(C Bridge)", fillcolor="#22543d", fontcolor="#6ee7b7"]
        }

        cli_srv -> server
        cli_cli -> client
        gui_srv -> server
        gui_cli -> client
        android -> client
        ios -> client

        label="Library & Module Architecture"
        labelloc=t fontname="Helvetica Bold" fontsize=14 fontcolor="#e2e8f0"
    }
"""))

# ============================================================
# 6. Threading model
# ============================================================
render_dot("threading_model", textwrap.dedent("""\
    digraph G {
        bgcolor="#0c111b"
        rankdir=TB
        node [shape=box, style="filled,rounded", fontname="Helvetica", fontsize=11,
              fillcolor="#141b2d", color="#1e2a42", fontcolor="#e2e8f0", penwidth=1.5]
        edge [color="#6366f1", fontname="Helvetica", fontsize=10, penwidth=1.5, fontcolor="#94a3b8"]

        subgraph cluster_server {
            label="Server Process" labeljust=l fontname="Helvetica Bold" fontsize=12
            fontcolor="#22d3ee" color="#22d3ee" style="rounded" bgcolor="#0f1629" penwidth=2

            main_s [label="Main Thread\\naccept() loop", fillcolor="#6366f1", fontcolor="white"]
            t1 [label="Client Thread 1\\nrecv + handle msgs", fillcolor="#1e2a42"]
            t2 [label="Client Thread 2\\nrecv + handle msgs", fillcolor="#1e2a42"]
            tn [label="Client Thread N\\n(up to 50)", fillcolor="#1e2a42"]
            mdns_t [label="mDNS Thread\\nannounce every 60s", fillcolor="#1e2a42"]
            mutex [label="clients_lock\\n(pthread_mutex)", fillcolor="#44403c", fontcolor="#fbbf24", shape=diamond]

            main_s -> t1 [label="spawn"]
            main_s -> t2 [label="spawn"]
            main_s -> tn [label="spawn", style=dashed]
            main_s -> mdns_t [label="spawn"]
            t1 -> mutex [label="lock", color="#fbbf24", style=dashed]
            t2 -> mutex [label="lock", color="#fbbf24", style=dashed]
        }

        subgraph cluster_client {
            label="Client Process" labeljust=l fontname="Helvetica Bold" fontsize=12
            fontcolor="#a78bfa" color="#a78bfa" style="rounded" bgcolor="#0f1629" penwidth=2

            main_c [label="Main Thread\\ninteractive input\\nor idle", fillcolor="#8b5cf6", fontcolor="white"]
            recv_t [label="Recv Thread\\nread server msgs\\ndispatch handlers", fillcolor="#1e2a42"]
            clip_t [label="Clipboard Thread\\npoll every 500ms\\ndetect changes via SHA-256", fillcolor="#1e2a42"]
            peers_lock [label="peers_lock\\n(pthread_mutex)", fillcolor="#44403c", fontcolor="#fbbf24", shape=diamond]

            main_c -> recv_t [label="spawn"]
            main_c -> clip_t [label="spawn"]
            recv_t -> peers_lock [label="lock", color="#fbbf24", style=dashed]
            clip_t -> peers_lock [label="lock", color="#fbbf24", style=dashed]
        }

        label="Threading Model"
        labelloc=t fontname="Helvetica Bold" fontsize=14 fontcolor="#e2e8f0"
    }
"""))

# ============================================================
# 7. Message types state machine
# ============================================================
render_dot("message_types", textwrap.dedent("""\
    digraph G {
        bgcolor="#0c111b"
        rankdir=LR
        node [shape=box, style="filled,rounded", fontname="Helvetica", fontsize=10,
              fillcolor="#141b2d", color="#1e2a42", fontcolor="#e2e8f0", penwidth=1.5,
              width=2.2, height=0.6]
        edge [color="#6366f1", fontname="Helvetica", fontsize=9, penwidth=1.2, fontcolor="#94a3b8"]

        subgraph cluster_c2s {
            label="Client -> Server" labeljust=l fontname="Helvetica Bold" fontsize=11
            fontcolor="#8b5cf6" color="#8b5cf6" style="rounded" bgcolor="#0f1629" penwidth=2

            hello [label="HELLO (0x01)\\nAuthentication request", fillcolor="#8b5cf6", fontcolor="white"]
            clip [label="CLIP (0x03)\\nClipboard content +\\noptional target list", fillcolor="#8b5cf6", fontcolor="white"]
            pong_c [label="PONG (0x06)\\nKeepalive response", fillcolor="#1e2a42"]
            bye_c [label="BYE (0x0A)\\nGraceful disconnect", fillcolor="#1e2a42"]
        }

        subgraph cluster_s2c {
            label="Server -> Client(s)" labeljust=l fontname="Helvetica Bold" fontsize=11
            fontcolor="#6366f1" color="#6366f1" style="rounded" bgcolor="#0f1629" penwidth=2

            welcome [label="WELCOME (0x02)\\nsession_id + peer list", fillcolor="#6366f1", fontcolor="white"]
            notify [label="CLIP_NOTIFY (0x04)\\nBroadcast / targeted\\nclipboard content", fillcolor="#6366f1", fontcolor="white"]
            ping_s [label="PING (0x05)\\nKeepalive challenge", fillcolor="#1e2a42"]
            join [label="PEER_JOIN (0x07)\\nNew peer notification", fillcolor="#22543d", fontcolor="#6ee7b7"]
            leave [label="PEER_LEAVE (0x08)\\nPeer departed", fillcolor="#22543d", fontcolor="#6ee7b7"]
            error [label="ERROR (0x09)\\nError code + message", fillcolor="#7f1d1d", fontcolor="#fca5a5"]
        }

        hello -> welcome [label="auth OK"]
        hello -> error [label="auth fail", color="#f87171"]
        clip -> notify [label="relay"]
        ping_s -> pong_c [label="respond"]

        label="NCBP Message Types"
        labelloc=t fontname="Helvetica Bold" fontsize=14 fontcolor="#e2e8f0"
    }
"""))

# ============================================================
# 8. PSK / Crypto flow
# ============================================================
render_dot("crypto_flow", textwrap.dedent("""\
    digraph G {
        bgcolor="#0c111b"
        rankdir=TB
        node [shape=box, style="filled,rounded", fontname="Helvetica", fontsize=11,
              fillcolor="#141b2d", color="#1e2a42", fontcolor="#e2e8f0", penwidth=1.5]
        edge [color="#f59e0b", fontname="Helvetica", fontsize=10, penwidth=1.5, fontcolor="#94a3b8"]

        pass [label="Passphrase\\n(user input)", fillcolor="#44403c", fontcolor="#fbbf24"]
        salt [label="Salt: \\"NCBP-v1-salt\\"", fillcolor="#1e2a42"]
        pbkdf2 [label="PBKDF2-HMAC-SHA256\\n100,000 iterations\\ndklen = 32 bytes", fillcolor="#6366f1", fontcolor="white"]
        psk [label="Pre-Shared Key\\n(32 bytes)", fillcolor="#22543d", fontcolor="#6ee7b7"]
        nonce [label="Random Nonce\\n(16 bytes)", fillcolor="#1e2a42"]
        hmac [label="HMAC-SHA256(PSK, nonce)\\n= auth_hash (32 bytes)", fillcolor="#8b5cf6", fontcolor="white"]
        hello [label="HELLO message:\\nnonce + auth_hash + name", fillcolor="#1e2a42"]
        verify [label="Server recomputes\\nHMAC-SHA256(PSK, nonce)\\nConstant-time compare", fillcolor="#6366f1", fontcolor="white"]

        pass -> pbkdf2
        salt -> pbkdf2
        pbkdf2 -> psk
        psk -> hmac
        nonce -> hmac
        hmac -> hello
        nonce -> hello
        hello -> verify
        psk -> verify [label="server has\\nsame PSK", style=dashed, color="#34d399"]

        subgraph cluster_clip {
            label="Content Integrity" fontname="Helvetica" fontsize=10
            fontcolor="#64748b" color="#1e2a42" style="dashed,rounded" bgcolor="#0f1629"
            content [label="Clipboard text", fillcolor="#1e2a42"]
            sha [label="SHA-256(text)\\n= content_hash", fillcolor="#8b5cf6", fontcolor="white"]
            clipmsg [label="CLIP payload:\\ntype + hash + text", fillcolor="#1e2a42"]
            content -> sha -> clipmsg
        }

        label="Cryptographic Operations"
        labelloc=t fontname="Helvetica Bold" fontsize=14 fontcolor="#e2e8f0"
    }
"""))

# ============================================================
# 9. mDNS discovery flow
# ============================================================
render_dot("mdns_discovery", textwrap.dedent("""\
    digraph G {
        bgcolor="#0c111b"
        rankdir=LR
        node [shape=box, style="filled,rounded", fontname="Helvetica", fontsize=11,
              fillcolor="#141b2d", color="#1e2a42", fontcolor="#e2e8f0", penwidth=1.5]
        edge [color="#22d3ee", fontname="Helvetica", fontsize=10, penwidth=1.5, fontcolor="#94a3b8"]

        subgraph cluster_srv {
            label="Server" fontname="Helvetica Bold" fontsize=11
            fontcolor="#6366f1" color="#6366f1" style="rounded" bgcolor="#0f1629" penwidth=2
            ann [label="mDNS Announcer\\nThread", fillcolor="#6366f1", fontcolor="white"]
            records [label="DNS Records:\\nPTR: _ncbp._tcp.local.\\nSRV: port 31337\\nTXT: v=1\\nA: server IP", fillcolor="#1e2a42"]
        }

        mcast [label="Multicast UDP\\n224.0.0.251:5353", fillcolor="#44403c", fontcolor="#fbbf24", shape=octagon]

        subgraph cluster_cli {
            label="Client" fontname="Helvetica Bold" fontsize=11
            fontcolor="#8b5cf6" color="#8b5cf6" style="rounded" bgcolor="#0f1629" penwidth=2
            query [label="PTR Query\\n_ncbp._tcp.local.", fillcolor="#8b5cf6", fontcolor="white"]
            parse [label="Parse Response\\nExtract host + port", fillcolor="#1e2a42"]
            connect [label="TCP Connect\\nto discovered server", fillcolor="#22543d", fontcolor="#6ee7b7"]
        }

        ann -> records [label="every 60s"]
        records -> mcast [label="send"]
        query -> mcast [label="query"]
        mcast -> parse [label="response"]
        parse -> connect

        label="mDNS Service Discovery"
        labelloc=t fontname="Helvetica Bold" fontsize=14 fontcolor="#e2e8f0"
    }
"""))

# ============================================================
# 10. Targeted send flow
# ============================================================
render_dot("targeted_send", textwrap.dedent("""\
    digraph G {
        bgcolor="#0c111b"
        rankdir=TB
        node [shape=box, style="filled,rounded", fontname="Helvetica", fontsize=11,
              fillcolor="#141b2d", color="#1e2a42", fontcolor="#e2e8f0", penwidth=1.5]
        edge [color="#8b5cf6", fontname="Helvetica", fontsize=10, penwidth=1.5, fontcolor="#94a3b8"]

        A [label="Client A\\n(sender)", fillcolor="#8b5cf6", fontcolor="white"]
        S [label="NCBP Server\\nparse target list\\nroute selectively", fillcolor="#6366f1", fontcolor="white"]
        B [label="Client B\\n(targeted)", fillcolor="#22543d", fontcolor="#6ee7b7"]
        C [label="Client C\\n(not targeted)", fillcolor="#7f1d1d", fontcolor="#fca5a5"]
        D [label="Client D\\n(targeted)", fillcolor="#22543d", fontcolor="#6ee7b7"]

        A -> S [label="CLIP + targets=[B, D]"]
        S -> B [label="CLIP_NOTIFY", color="#34d399"]
        S -> D [label="CLIP_NOTIFY", color="#34d399"]
        S -> C [label="", style=invis]

        note [label="Client C never receives\\nthe data — server-side\\nenforcement, not just\\nclient-side filtering",
              fillcolor="#44403c", fontcolor="#fbbf24", shape=note]
        C -> note [style=dashed, color="#64748b", dir=none]

        label="Targeted Send — Server-Side Routing"
        labelloc=t fontname="Helvetica Bold" fontsize=14 fontcolor="#e2e8f0"
    }
"""))

# ============================================================
# 11. Secret Send (future) sequence
# ============================================================
render_dot("secret_send", textwrap.dedent("""\
    digraph G {
        bgcolor="#0c111b"
        rankdir=TB
        node [shape=box, style="filled,rounded", fontname="Helvetica", fontsize=11,
              fillcolor="#141b2d", color="#1e2a42", fontcolor="#e2e8f0", penwidth=1.5]
        edge [color="#f59e0b", fontname="Helvetica", fontsize=10, penwidth=1.5, fontcolor="#94a3b8"]

        label_future [label="DESIGNED — NOT YET IMPLEMENTED", fillcolor="#7f1d1d", fontcolor="#fca5a5", shape=note]

        sender [label="Sender", fillcolor="#8b5cf6", fontcolor="white", shape=ellipse]
        gen [label="1. Generate ephemeral\\nX25519 key pair", fillcolor="#1e2a42"]
        dh [label="2. X25519 DH:\\nshared_secret =\\nsender_priv * target_pub", fillcolor="#1e2a42"]
        hkdf [label="3. HKDF-SHA256\\nsalt: \\"NCBP-secret-send\\"\\ninfo: sender_id || target_id", fillcolor="#6366f1", fontcolor="white"]
        enc [label="4. AES-256-GCM encrypt\\nnonce + ciphertext + tag", fillcolor="#8b5cf6", fontcolor="white"]
        msg [label="5. SECURE_SEND\\nflags + TTL + ephemeral_pub\\n+ encrypted payload", fillcolor="#1e2a42"]
        server [label="Server\\n(opaque relay —\\ncannot decrypt)", fillcolor="#44403c", fontcolor="#fbbf24", shape=octagon]
        recv [label="6. SECURE_RECV\\nto target only", fillcolor="#1e2a42"]
        dec [label="7. Target decrypts\\nwith own private key", fillcolor="#22543d", fontcolor="#6ee7b7"]
        ack [label="8. SECURE_ACK\\nDELIVERED / READ", fillcolor="#1e2a42"]

        sender -> gen -> dh -> hkdf -> enc -> msg -> server -> recv -> dec -> ack

        label="Secret Send — End-to-End Encrypted (Future)"
        labelloc=t fontname="Helvetica Bold" fontsize=14 fontcolor="#e2e8f0"
    }
"""))

# ============================================================
# 12. Platform support matrix (as a diagram)
# ============================================================
render_dot("platform_support", textwrap.dedent("""\
    digraph G {
        bgcolor="#0c111b"
        rankdir=TB
        node [shape=box, style="filled,rounded", fontname="Helvetica", fontsize=11,
              fillcolor="#141b2d", color="#1e2a42", fontcolor="#e2e8f0", penwidth=1.5]

        core [label="libncbp.a\\nPure C Core Library\\n(protocol + crypto + I/O)", fillcolor="#6366f1", fontcolor="white", shape=octagon, width=3]

        subgraph cluster_platforms {
            label="Platforms" labeljust=c fontname="Helvetica Bold" fontsize=12
            fontcolor="#e2e8f0" color="#1e2a42" style="rounded" bgcolor="#0f1629"

            linux [label="Linux\\nCLI + GTK3 GUI\\nxclip / xsel / wl-clipboard", fillcolor="#22543d", fontcolor="#6ee7b7"]
            macos [label="macOS\\nCLI\\npbcopy / pbpaste", fillcolor="#22543d", fontcolor="#6ee7b7"]
            android [label="Android\\nKotlin + Compose\\nNDK / JNI bridge", fillcolor="#22543d", fontcolor="#6ee7b7"]
            ios [label="iOS\\nSwiftUI\\nC bridging header", fillcolor="#22543d", fontcolor="#6ee7b7"]
        }

        core -> linux [color="#34d399", penwidth=1.5]
        core -> macos [color="#34d399", penwidth=1.5]
        core -> android [color="#34d399", penwidth=1.5]
        core -> ios [color="#34d399", penwidth=1.5]

        label="Platform Support"
        labelloc=t fontname="Helvetica Bold" fontsize=14 fontcolor="#e2e8f0"
    }
"""))

print(f"\nAll diagrams generated in {OUTDIR}/")
