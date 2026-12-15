import SwiftUI

/// The number of players, their names and who of them are bots. The last
/// game's choices come back for the next one, also after the app restarts.
struct SetupView: View {
    @Environment(GameModel.self) private var model
    @State private var playerCount = SetupDefaults.playerCount
    @State private var names = SetupDefaults.names
    @State private var bots = SetupDefaults.bots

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
                        TextField(
                            AppLanguage.localized( "Name of player \(index + 1)"),
                            text: $names[index],
                            prompt: Text(GameModel.defaultName(index))
                        )
                        Picker(AppLanguage.localized( "Who plays for player \(index + 1)"), selection: $bots[index]) {
                            Label("Human", systemImage: "person.fill").tag(GameModel.BotLevel?.none)
                            Divider()
                            ForEach(GameModel.BotLevel.allCases, id: \.self) { level in
                                Label(level.name, systemImage: "cpu").tag(GameModel.BotLevel?.some(level))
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

            Button {
                SetupDefaults.save(playerCount: playerCount, names: names, bots: bots)
                model.start(seats: (0..<playerCount).map { GameModel.Seat(name: names[$0], bot: bots[$0]) })
            } label: {
                Text("Start Game")
                    .frame(minWidth: 160)
            }
            .controlSize(.large)
            .buttonStyle(.borderedProminent)
            .keyboardShortcut(.defaultAction)
        }
        .padding(40)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(.background.secondary)
    }
}

/// The setup screen's choices, kept in the user defaults.
enum SetupDefaults {
    private static let countKey = "setup.playerCount"
    private static let namesKey = "setup.names"
    /// A bot level's raw value for each seat, -1 for a person.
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
    static var bots: [GameModel.BotLevel?] {
        let fallback: [GameModel.BotLevel?] = [nil] + Array(repeating: .normal, count: GameModel.maxPlayers - 1)
        guard let saved = UserDefaults.standard.array(forKey: botsKey) as? [Int] else { return fallback }
        return (0..<GameModel.maxPlayers).map { index in
            saved.indices.contains(index) ? GameModel.BotLevel(rawValue: saved[index]) : fallback[index]
        }
    }

    static func save(playerCount: Int, names: [String], bots: [GameModel.BotLevel?]) {
        let defaults = UserDefaults.standard
        defaults.set(playerCount, forKey: countKey)
        defaults.set(names, forKey: namesKey)
        defaults.set(bots.map { $0?.rawValue ?? -1 }, forKey: botsKey)
    }
}

#Preview {
    SetupView()
        .environment(GameModel())
}
