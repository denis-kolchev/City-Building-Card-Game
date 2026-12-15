import SwiftUI

/// The number of players and their names.
struct SetupView: View {
    @Environment(GameModel.self) private var model
    @State private var playerCount = 2
    @State private var names: [String] = Array(repeating: "", count: GameModel.maxPlayers)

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
                    TextField(
                        String(localized: "Name of player \(index + 1)"),
                        text: $names[index],
                        prompt: Text(GameModel.defaultName(index))
                    )
                }
            }
            .formStyle(.grouped)
            .frame(width: 420)
            .fixedSize(horizontal: false, vertical: true)
            .scrollDisabled(true)

            Button {
                model.start(names: Array(names.prefix(playerCount)))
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
