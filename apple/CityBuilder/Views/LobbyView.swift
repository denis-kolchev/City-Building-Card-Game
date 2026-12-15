import SwiftUI

/// The host's open table: where the others join, and the seats filling up.
struct HostLobbyView: View {
    @Environment(NetPlay.self) private var net

    var body: some View {
        LobbyPage(title: "Network Game") {
            if let host = net.host {
                let addresses = NetHost.localAddresses()
                Text("Others join at \(addresses.isEmpty ? "127.0.0.1" : addresses.joined(separator: ", ")), port \(Int(host.port)).")
                    .foregroundStyle(.secondary)
                    .textSelection(.enabled)
                    .multilineTextAlignment(.center)
                    .frame(width: 480)

                SeatList(seats: host.lobby, you: -1)

                HStack {
                    Button("Cancel") { net.close() }
                        .keyboardShortcut(.cancelAction)
                    Button("Start Game") { host.start() }
                        .buttonStyle(.borderedProminent)
                        .keyboardShortcut(.defaultAction)
                        .disabled(!host.canStart)
                }
                .controlSize(.large)
            }
        }
    }
}

/// The form to join a table, with the tables found in the local network.
struct JoinLobbyView: View {
    @Environment(NetPlay.self) private var net
    @State private var name = UserDefaults.standard.string(forKey: NetPlay.nameKey) ?? ""
    @State private var address = UserDefaults.standard.string(forKey: NetPlay.addressKey) ?? ""
    @State private var port = Int(NetPlay.hostPort)

    private var status: NetClient.Status { net.client?.status ?? .idle }
    private var busy: Bool { status == .connecting || status == .waiting }

    var body: some View {
        LobbyPage(title: "Join a Network Game") {
            Text("Pick a game in your network, or ask the host for the address of their computer.")
                .foregroundStyle(.secondary)
                .multilineTextAlignment(.center)
                .frame(width: 480)

            if !busy {
                foundTables
            }

            Form {
                TextField("Name", text: $name, prompt: Text("Your name"))
                TextField("Host address", text: $address, prompt: Text(verbatim: "192.168.1.20"))
                TextField("Port", value: $port, format: .number.grouping(.never))
            }
            .formStyle(.grouped)
            .frame(width: 480)
            .fixedSize(horizontal: false, vertical: true)
            .scrollDisabled(true)
            .disabled(busy)
            .onSubmit(join)

            if let message = net.client?.message, !message.isEmpty {
                Text(message)
                    .foregroundStyle(.secondary)
                    .multilineTextAlignment(.center)
                    .frame(width: 480)
            }
            if status == .waiting, let client = net.client, !client.lobby.isEmpty {
                SeatList(seats: client.lobby, you: client.seat)
            }

            HStack {
                Button("Back") { net.close() }
                    .keyboardShortcut(.cancelAction)
                Button("Join", action: join)
                    .buttonStyle(.borderedProminent)
                    .keyboardShortcut(.defaultAction)
                    .disabled(busy || address.trimmingCharacters(in: .whitespaces).isEmpty)
            }
            .controlSize(.large)
        }
        // Looks for tables while the form waits for a choice.
        .onAppear { updateFinder() }
        .onDisappear { net.finder.stop() }
        .onChange(of: busy) { updateFinder() }
    }

    private var foundTables: some View {
        VStack(alignment: .leading, spacing: 10) {
            if net.finder.tables.isEmpty {
                HStack(spacing: 8) {
                    ProgressView().controlSize(.small)
                    Text("Looking for games in your network…")
                        .foregroundStyle(.secondary)
                }
                .frame(maxWidth: .infinity)
            }
            ForEach(net.finder.tables) { table in
                HStack {
                    VStack(alignment: .leading, spacing: 2) {
                        Text(table.name.isEmpty ? table.address : table.name)
                        Text(verbatim: "\(table.address) · \(Self.state(of: table))")
                            .font(.caption)
                            .foregroundStyle(.secondary)
                    }
                    Spacer()
                    Button("Join") {
                        address = table.address
                        port = Int(table.port)
                        join()
                    }
                    .disabled(!table.joinable)
                }
            }
        }
        .padding(.horizontal, 16)
        .padding(.vertical, 12)
        .frame(width: 480)
        .background(.background, in: RoundedRectangle(cornerRadius: 10))
    }

    private static func state(of table: LanDiscovery.Table) -> String {
        if !table.compatible {
            return AppLanguage.localized("Another version of the game")
        }
        if table.open == 0 {
            return AppLanguage.localized("No free seat")
        }
        return AppLanguage.localized("Open seats: \(table.open) of \(table.seats)")
    }

    private func updateFinder() {
        if busy {
            net.finder.stop()
        } else if !net.finder.isRunning {
            net.finder.start()
        }
    }

    private func join() {
        let trimmed = address.trimmingCharacters(in: .whitespaces)
        guard !busy, !trimmed.isEmpty, (1...65535).contains(port) else { return }
        net.join(address: trimmed, port: UInt16(port), name: name)
    }
}

/// Who sits where before the game.
private struct SeatList: View {
    let seats: [NetMessages.LobbySeat]
    /// This Mac's seat, or -1.
    let you: Int

    var body: some View {
        VStack(spacing: 10) {
            ForEach(Array(seats.enumerated()), id: \.offset) { index, seat in
                HStack {
                    Image(systemName: seat.bot != nil ? "cpu" : (index == you ? "person.crop.circle.fill" : "person.crop.circle"))
                        .foregroundStyle(index == you ? Color.accentColor : .secondary)
                        .frame(width: 22)
                    Text(seat.open ? GameModel.defaultName(index) : seat.name)
                        .foregroundStyle(seat.open ? .secondary : .primary)
                    Spacer()
                    Text(state(of: seat, at: index))
                        .foregroundStyle(.secondary)
                }
            }
        }
        .padding(.horizontal, 16)
        .padding(.vertical, 12)
        .frame(width: 480)
        .background(.background, in: RoundedRectangle(cornerRadius: 10))
    }

    private func state(of seat: NetMessages.LobbySeat, at index: Int) -> String {
        if seat.open {
            return AppLanguage.localized("Waiting for a player…")
        }
        if let bot = seat.bot {
            return bot.name
        }
        return index == you ? AppLanguage.localized("You") : AppLanguage.localized("Ready")
    }
}

/// A page of the lobby: a title and the content, in the middle of the window.
private struct LobbyPage<Content: View>: View {
    let title: LocalizedStringKey
    @ViewBuilder let content: Content

    var body: some View {
        VStack(spacing: 20) {
            Image(systemName: "network")
                .font(.system(size: 48))
                .foregroundStyle(.orange)
            Text(title)
                .font(.largeTitle.bold())
            content
        }
        .padding(40)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(.background.secondary)
    }
}
