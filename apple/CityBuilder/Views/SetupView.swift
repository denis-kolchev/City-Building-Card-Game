import SwiftUI

/// Who plays at a seat: a person at this Mac, a person at another computer,
/// or a bot.
enum SeatKind: Hashable {
    case person
    case network
    case bot(GameModel.BotLevel)

    var bot: GameModel.BotLevel? {
        if case let .bot(level) = self { level } else { nil }
    }
}

/// The number of players, their names and who of them are bots or people at
/// other computers. The last game's choices come back for the next one, also
/// after the app restarts. A seat for a network player opens the table for
/// the others; this Mac can also join someone else's table.
struct SetupView: View {
    @Environment(GameModel.self) private var model
    @Environment(NetPlay.self) private var net
    @State private var playerCount = SetupDefaults.playerCount
    @State private var names = SetupDefaults.names
    @State private var kinds = SetupDefaults.kinds
    @State private var hostError: String?

    var body: some View {
        VStack(spacing: 28) {
            VStack(spacing: 8) {
                Image(systemName: "building.2.crop.circle.fill")
                    .font(.system(size: 64))
                    .foregroundStyle(.orange)
                Text("City Builder")
                    .font(.largeTitle.bold())
                Text("Build all four landmarks before the other mayors do.")
                    .foregroundStyle(.secondary)
            }

            Form {
                Picker("Players", selection: $playerCount) {
                    ForEach(GameModel.minPlayers...GameModel.maxPlayers, id: \.self) { count in
                        Text("\(count)").tag(count)
                    }
                }
                .pickerStyle(.segmented)

                ForEach(0..<playerCount, id: \.self) { index in
                    HStack {
                        // The person at another computer brings their own name.
                        TextField(
                            AppLanguage.localized( "Name of player \(index + 1)"),
                            text: kinds[index] == .network ? .constant("") : $names[index],
                            prompt: Text(kinds[index] == .network ? AppLanguage.localized("Network Player") : GameModel.defaultName(index))
                        )
                        .disabled(kinds[index] == .network)
                        Picker(AppLanguage.localized( "Who plays for player \(index + 1)"), selection: $kinds[index]) {
                            Label("Human", systemImage: "person.fill").tag(SeatKind.person)
                            Label("Network Player", systemImage: "network").tag(SeatKind.network)
                            Divider()
                            ForEach(GameModel.BotLevel.allCases, id: \.self) { level in
                                Label(level.name, systemImage: "cpu").tag(SeatKind.bot(level))
                            }
                        }
                        .labelsHidden()
                        .fixedSize()
                    }
                }
            }
            .formStyle(.grouped)
            .frame(width: 480)
            .fixedSize(horizontal: false, vertical: true)
            .scrollDisabled(true)

            VStack(spacing: 12) {
                Button(action: start) {
                    Text("Start Game")
                        .frame(minWidth: 160)
                }
                .buttonStyle(.borderedProminent)
                .keyboardShortcut(.defaultAction)

                Button {
                    net.showJoin()
                } label: {
                    Text("Join a Network Game…")
                        .frame(minWidth: 160)
                }
            }
            .controlSize(.large)
        }
        .alert(AppLanguage.localized("Network Game"), isPresented: Binding(get: { hostError != nil }, set: { if !$0 { hostError = nil } })) {
            Button("OK") { hostError = nil }
        } message: {
            Text(hostError ?? "")
        }
        .padding(40)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(.background.secondary)
    }

    /// A game at this Mac, or the table that waits for the network players.
    private func start() {
        SetupDefaults.save(playerCount: playerCount, names: names, kinds: kinds)
        let seats = (0..<playerCount).map { index in
            GameModel.Seat(name: kinds[index] == .network ? "" : names[index], bot: kinds[index].bot,
                           remote: kinds[index] == .network)
        }
        guard seats.contains(where: \.remote) else {
            model.start(seats: seats)
            return
        }
        Task {
            hostError = await net.host(seats: seats)
        }
    }
}

/// The setup screen's choices, kept in the user defaults.
enum SetupDefaults {
    private static let countKey = "setup.playerCount"
    private static let namesKey = "setup.names"
    /// A bot level's raw value for each seat, -1 for a person, -2 for a
    /// person at another computer.
    private static let botsKey = "setup.bots"

    static var playerCount: Int {
        let count = UserDefaults.standard.integer(forKey: countKey)
        return count == 0 ? GameModel.minPlayers : min(max(count, GameModel.minPlayers), GameModel.maxPlayers)
    }

    static var names: [String] {
        let saved = UserDefaults.standard.stringArray(forKey: namesKey) ?? []
        return (0..<GameModel.maxPlayers).map { saved.indices.contains($0) ? saved[$0] : "" }
    }

    /// The first seat is a person's, the others are Normal bots, unless changed.
    static var kinds: [SeatKind] {
        let fallback: [SeatKind] = [.person] + Array(repeating: .bot(.normal), count: GameModel.maxPlayers - 1)
        guard let saved = UserDefaults.standard.array(forKey: botsKey) as? [Int] else { return fallback }
        return (0..<GameModel.maxPlayers).map { index in
            guard saved.indices.contains(index) else { return fallback[index] }
            switch saved[index] {
            case -2: return .network
            case let raw: return GameModel.BotLevel(rawValue: raw).map(SeatKind.bot) ?? .person
            }
        }
    }

    static func save(playerCount: Int, names: [String], kinds: [SeatKind]) {
        let defaults = UserDefaults.standard
        defaults.set(playerCount, forKey: countKey)
        defaults.set(names, forKey: namesKey)
        defaults.set(kinds.map { kind in
            switch kind {
            case .person: -1
            case .network: -2
            case let .bot(level): level.rawValue
            }
        }, forKey: botsKey)
    }
}

#Preview {
    let model = GameModel()
    SetupView()
        .environment(model)
        .environment(NetPlay(model: model))
}
