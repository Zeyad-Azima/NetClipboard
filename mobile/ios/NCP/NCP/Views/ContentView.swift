import SwiftUI

struct ContentView: View {
    @EnvironmentObject var client: NcbpClient

    @State private var host = "192.168.1.100"
    @State private var port = "31337"
    @State private var passphrase = "netclipboard"
    @State private var deviceName = ""
    @State private var useTls = true
    @State private var sendText = ""

    var body: some View {
        NavigationView {
            ScrollView {
                VStack(spacing: 16) {
                    connectionSection
                    modeSection
                    peersSection
                    sendSection
                    historySection
                    logSection
                }
                .padding(.horizontal, 16)
                .padding(.vertical, 12)
            }
            .background(NcbpTheme.bgDeep.ignoresSafeArea())
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .principal) {
                    Text("NCBP Client")
                        .font(.system(size: 17, weight: .bold))
                        .foregroundColor(NcbpTheme.textPrimary)
                }
                ToolbarItem(placement: .navigationBarTrailing) {
                    StatusBadge(connected: client.isConnected)
                }
            }
            .toolbarBackground(NcbpTheme.bgCard, for: .navigationBar)
            .toolbarBackground(.visible, for: .navigationBar)
        }
        .navigationViewStyle(.stack)
    }

    // MARK: - Connection

    private var connectionSection: some View {
        VStack(alignment: .leading, spacing: 12) {
            SectionTitle(text: "CONNECTION")

            CardView {
                VStack(spacing: 14) {
                    HStack(spacing: 12) {
                        VStack(alignment: .leading, spacing: 4) {
                            FieldLabel(text: "Server")
                            NcbpTextField(placeholder: "192.168.1.100", text: $host)
                        }
                        VStack(alignment: .leading, spacing: 4) {
                            FieldLabel(text: "Port")
                            NcbpTextField(placeholder: "31337", text: $port)
                                .frame(width: 90)
                        }
                    }

                    HStack(spacing: 12) {
                        VStack(alignment: .leading, spacing: 4) {
                            FieldLabel(text: "Passphrase")
                            NcbpTextField(placeholder: "passphrase", text: $passphrase, isSecure: true)
                        }
                        VStack(alignment: .leading, spacing: 4) {
                            FieldLabel(text: "Device name")
                            NcbpTextField(placeholder: "My-iPhone", text: $deviceName)
                                .frame(width: 130)
                        }
                    }

                    HStack {
                        Toggle(isOn: $useTls) {
                            Text("TLS 1.3 encryption")
                                .font(.system(size: 13))
                                .foregroundColor(NcbpTheme.textSecondary)
                        }
                        .toggleStyle(SwitchToggleStyle(tint: NcbpTheme.accent))
                        Spacer()
                    }

                    HStack(spacing: 10) {
                        Button("Connect") {
                            client.connect(
                                host: host,
                                port: Int(port) ?? 31337,
                                passphrase: passphrase,
                                deviceName: deviceName,
                                useTls: useTls
                            )
                        }
                        .buttonStyle(PrimaryButtonStyle(disabled: client.isConnected))
                        .disabled(client.isConnected)

                        Button("Disconnect") {
                            client.disconnect()
                        }
                        .buttonStyle(DangerButtonStyle(disabled: !client.isConnected))
                        .disabled(!client.isConnected)

                        Spacer()
                    }
                }
            }
        }
    }

    // MARK: - Mode

    private var modeSection: some View {
        VStack(alignment: .leading, spacing: 12) {
            SectionTitle(text: "MODE")

            CardView {
                Picker("Mode", selection: $client.mode) {
                    ForEach(NcbpMode.allCases, id: \.self) { mode in
                        Text(mode.label).tag(mode)
                    }
                }
                .pickerStyle(.segmented)
                .colorMultiply(NcbpTheme.accent)
            }
        }
    }

    // MARK: - Peers

    private var peersSection: some View {
        VStack(alignment: .leading, spacing: 12) {
            SectionTitle(text: "PEERS")

            CardView {
                if client.peers.isEmpty {
                    HStack {
                        Spacer()
                        Text("No peers connected")
                            .font(.system(size: 13))
                            .foregroundColor(NcbpTheme.textDim)
                            .padding(.vertical, 20)
                        Spacer()
                    }
                } else {
                    VStack(spacing: 0) {
                        HStack {
                            Text("DEVICE")
                                .frame(maxWidth: .infinity, alignment: .leading)
                            Text("SEND")
                                .frame(width: 60)
                            Text("RECV")
                                .frame(width: 60)
                        }
                        .font(.system(size: 10, weight: .bold))
                        .foregroundColor(NcbpTheme.textMuted)
                        .tracking(0.5)
                        .padding(.horizontal, 16)
                        .padding(.vertical, 10)
                        .background(NcbpTheme.bgCard)

                        Divider().background(NcbpTheme.border)

                        ForEach(client.peers.indices, id: \.self) { idx in
                            HStack {
                                Text(client.peers[idx].name)
                                    .font(.system(size: 14, weight: .medium))
                                    .foregroundColor(NcbpTheme.textPrimary)
                                    .frame(maxWidth: .infinity, alignment: .leading)

                                Toggle("", isOn: Binding(
                                    get: { client.peers[idx].sendTo },
                                    set: {
                                        client.peers[idx].sendTo = $0
                                        client.applyFilters()
                                    }
                                ))
                                .toggleStyle(SwitchToggleStyle(tint: NcbpTheme.accent))
                                .frame(width: 60)

                                Toggle("", isOn: Binding(
                                    get: { client.peers[idx].recvFrom },
                                    set: {
                                        client.peers[idx].recvFrom = $0
                                        client.applyFilters()
                                    }
                                ))
                                .toggleStyle(SwitchToggleStyle(tint: NcbpTheme.cyan))
                                .frame(width: 60)
                            }
                            .padding(.horizontal, 16)
                            .padding(.vertical, 12)
                            .background(NcbpTheme.bgInput)

                            if idx < client.peers.count - 1 {
                                Divider().background(NcbpTheme.border)
                            }
                        }
                    }
                }
            }
        }
    }

    // MARK: - Send

    private var sendSection: some View {
        VStack(alignment: .leading, spacing: 12) {
            SectionTitle(text: "SEND CLIPBOARD")

            CardView {
                HStack(spacing: 10) {
                    TextField("Type text and tap Send...", text: $sendText)
                        .font(.system(size: 14, design: .monospaced))
                        .foregroundColor(NcbpTheme.textPrimary)
                        .padding(12)
                        .background(NcbpTheme.bgInput)
                        .cornerRadius(10)
                        .overlay(
                            RoundedRectangle(cornerRadius: 10)
                                .stroke(NcbpTheme.border, lineWidth: 1)
                        )
                        .accentColor(NcbpTheme.accent)
                        .onSubmit { doSend() }

                    Button("Send") { doSend() }
                        .buttonStyle(PrimaryButtonStyle(disabled: !client.isConnected))
                        .disabled(!client.isConnected)
                }
            }
        }
    }

    private func doSend() {
        guard !sendText.isEmpty, client.isConnected else { return }
        client.sendClip(sendText)
        sendText = ""
    }

    // MARK: - History

    private var historySection: some View {
        VStack(alignment: .leading, spacing: 12) {
            SectionTitle(text: "CLIPBOARD HISTORY")

            CardView {
                if client.clipHistory.isEmpty {
                    HStack {
                        Spacer()
                        Text("No clips received yet")
                            .font(.system(size: 13))
                            .foregroundColor(NcbpTheme.textDim)
                            .padding(.vertical, 16)
                        Spacer()
                    }
                } else {
                    ScrollView {
                        LazyVStack(alignment: .leading, spacing: 8) {
                            ForEach(client.clipHistory) { entry in
                                VStack(alignment: .leading, spacing: 4) {
                                    HStack {
                                        Text(entry.source)
                                            .font(.system(size: 11, weight: .bold))
                                            .foregroundColor(NcbpTheme.accentLight)

                                        Spacer()

                                        Text(entry.timestamp, style: .time)
                                            .font(.system(size: 10, design: .monospaced))
                                            .foregroundColor(NcbpTheme.textDim)
                                    }

                                    Text(entry.text)
                                        .font(.system(size: 13, design: .monospaced))
                                        .foregroundColor(NcbpTheme.histPurple)
                                        .lineLimit(3)
                                }
                                .padding(.horizontal, 12)
                                .padding(.vertical, 10)
                                .background(NcbpTheme.bgInput)
                                .cornerRadius(8)
                            }
                        }
                        .padding(4)
                    }
                    .frame(maxHeight: 200)
                }
            }
        }
    }

    // MARK: - Log

    private var logSection: some View {
        VStack(alignment: .leading, spacing: 12) {
            SectionTitle(text: "EVENT LOG")

            CardView {
                if client.logs.isEmpty {
                    HStack {
                        Spacer()
                        Text("No events")
                            .font(.system(size: 13))
                            .foregroundColor(NcbpTheme.textDim)
                            .padding(.vertical, 16)
                        Spacer()
                    }
                } else {
                    ScrollViewReader { proxy in
                        ScrollView {
                            LazyVStack(alignment: .leading, spacing: 2) {
                                ForEach(client.logs) { entry in
                                    HStack(alignment: .top, spacing: 8) {
                                        Text(entry.timestamp, style: .time)
                                            .font(.system(size: 10, design: .monospaced))
                                            .foregroundColor(NcbpTheme.textDim)

                                        Text(entry.message)
                                            .font(.system(size: 12, design: .monospaced))
                                            .foregroundColor(NcbpTheme.logGreen)
                                    }
                                    .id(entry.id)
                                }
                            }
                            .padding(12)
                        }
                        .frame(maxHeight: 180)
                        .onChange(of: client.logs.count) { _ in
                            if let last = client.logs.last {
                                withAnimation { proxy.scrollTo(last.id, anchor: .bottom) }
                            }
                        }
                    }
                }
            }
        }
    }
}
