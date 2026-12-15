import SwiftUI

/// The number of players, their names and who of them are bots.
struct SetupView: View {
    @Environment(GameModel.self) private var model
    @State private var playerCount = 2
    @State private var names: [String] = Array(repeating: "", count: GameModel.maxPlayers)
    /// The first seat is a person's, the others are Normal bots, unless changed.
    @State private var bots: [GameModel.BotLevel?] = [nil] + Array(repeating: .normal, count: GameModel.maxPlayers - 1)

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

#Preview {
    SetupView()
        .environment(GameModel())
}
