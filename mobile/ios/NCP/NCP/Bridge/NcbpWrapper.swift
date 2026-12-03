import Foundation
import Combine

enum NcbpMode: Int, CaseIterable {
    case both = 0
    case sendOnly = 1
    case recvOnly = 2

    var label: String {
        switch self {
        case .both: return "Send + Receive"
        case .sendOnly: return "Send Only"
        case .recvOnly: return "Receive Only"
        }
    }
}

struct ClipEntry: Identifiable {
    let id = UUID()
    let text: String
    let source: String
    let timestamp: Date
}

struct LogEntry: Identifiable {
    let id = UUID()
    let message: String
    let timestamp: Date
}

struct PeerInfo: Identifiable, Hashable {
    let id = UUID()
    let name: String
    var sendTo: Bool = true
    var recvFrom: Bool = true
}

final class NcbpClient: ObservableObject {
    @Published var isConnected = false
    @Published var peers: [PeerInfo] = []
    @Published var clipHistory: [ClipEntry] = []
    @Published var logs: [LogEntry] = []
    @Published var mode: NcbpMode = .both {
        didSet { ncbp_ios_set_mode(&client, Int32(mode.rawValue)) }
    }

    private var client = ncbp_ios_client_t()
    private var pollTimer: Timer?

    func log(_ msg: String) {
        DispatchQueue.main.async {
            self.logs.append(LogEntry(message: msg, timestamp: Date()))
            if self.logs.count > 200 { self.logs.removeFirst() }
        }
    }

    func connect(host: String, port: Int, passphrase: String, deviceName: String, useTls: Bool) {
        let name = deviceName.isEmpty ? "iOS-Client" : deviceName
        let pass = passphrase.isEmpty ? "netclipboard" : passphrase

        let rc = host.withCString { h in
            name.withCString { n in
                pass.withCString { p in
                    ncbp_ios_init(&client, h, Int32(port), p, n, useTls ? 1 : 0)
                }
            }
        }

        if rc != 0 {
            log("Init failed")
            return
        }

        ncbp_ios_set_mode(&client, Int32(mode.rawValue))

        let clientPtr = UnsafeMutablePointer<ncbp_ios_client_t>.allocate(capacity: 1)
        clientPtr.initialize(from: &client, count: 1)
        client.cb_ctx = UnsafeMutableRawPointer(Unmanaged.passUnretained(self).toOpaque())

        client.clip_cb = { text, len, sourceName, ctx in
            guard let ctx = ctx,
                  let text = text,
                  let sourceName = sourceName else { return }
            let obj = Unmanaged<NcbpClient>.fromOpaque(ctx).takeUnretainedValue()
            let str = String(cString: text)
            let src = String(cString: sourceName)
            DispatchQueue.main.async {
                obj.clipHistory.insert(
                    ClipEntry(text: String(str.prefix(Int(len))), source: src, timestamp: Date()),
                    at: 0
                )
                if obj.clipHistory.count > 100 { obj.clipHistory.removeLast() }
            }
            obj.log("Clipboard from \(src): \(str.prefix(50))")
        }

        client.peer_cb = { name, joined, ctx in
            guard let ctx = ctx, let name = name else { return }
            let obj = Unmanaged<NcbpClient>.fromOpaque(ctx).takeUnretainedValue()
            let n = String(cString: name)
            obj.log("Peer \(n) \(joined != 0 ? "joined" : "left")")
        }

        log("Connecting to \(host):\(port) as '\(name)'\(useTls ? " (TLS)" : "")")

        ncbp_ios_connect(&client)

        DispatchQueue.main.asyncAfter(deadline: .now() + 1.0) {
            self.isConnected = ncbp_ios_is_connected(&self.client) != 0
            if self.isConnected {
                self.log("Connected")
            } else {
                self.log("Connection pending...")
            }
        }

        pollTimer = Timer.scheduledTimer(withTimeInterval: 2.0, repeats: true) { [weak self] _ in
            self?.refreshState()
        }
    }

    func disconnect() {
        pollTimer?.invalidate()
        pollTimer = nil
        ncbp_ios_disconnect(&client)
        DispatchQueue.main.async {
            self.isConnected = false
            self.peers = []
        }
        log("Disconnected")
    }

    func sendClip(_ text: String) {
        guard !text.isEmpty else { return }
        text.withCString { cstr in
            ncbp_ios_send_clip(&client, cstr, text.utf8.count)
        }
        log("Sent clipboard (\(text.utf8.count) bytes)")
    }

    private func refreshState() {
        let connected = ncbp_ios_is_connected(&client) != 0
        let count = Int(ncbp_ios_peer_count(&client))

        var newPeers: [PeerInfo] = []
        for i in 0..<count {
            var buf = [CChar](repeating: 0, count: 256)
            if ncbp_ios_peer_name(&client, Int32(i), &buf, 256) == 0 {
                let name = String(cString: buf)
                let existing = peers.first(where: { $0.name == name })
                newPeers.append(PeerInfo(
                    name: name,
                    sendTo: existing?.sendTo ?? true,
                    recvFrom: existing?.recvFrom ?? true
                ))
            }
        }

        DispatchQueue.main.async {
            self.isConnected = connected
            self.peers = newPeers
        }
    }

    func applyFilters() {
        client.client.send_to_count = 0
        client.client.recv_from_count = 0

        let allSend = peers.allSatisfy { $0.sendTo }
        let allRecv = peers.allSatisfy { $0.recvFrom }

        if !allSend {
            for peer in peers where peer.sendTo {
                let idx = Int(client.client.send_to_count)
                guard idx < Int(NCBP_MAX_CLIENTS) else { break }
                peer.name.withCString { cstr in
                    strncpy(&client.client.send_to.0.0 + idx * (Int(NCBP_MAX_DEVICE_NAME) + 1),
                            cstr, Int(NCBP_MAX_DEVICE_NAME))
                }
                client.client.send_to_count += 1
            }
        }

        if !allRecv {
            for peer in peers where peer.recvFrom {
                let idx = Int(client.client.recv_from_count)
                guard idx < Int(NCBP_MAX_CLIENTS) else { break }
                peer.name.withCString { cstr in
                    strncpy(&client.client.recv_from.0.0 + idx * (Int(NCBP_MAX_DEVICE_NAME) + 1),
                            cstr, Int(NCBP_MAX_DEVICE_NAME))
                }
                client.client.recv_from_count += 1
            }
        }

        log("Filters: send-to=\(client.client.send_to_count), recv-from=\(client.client.recv_from_count)")
    }
}
