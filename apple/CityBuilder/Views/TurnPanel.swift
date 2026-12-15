import SwiftUI

/// The right column: whose turn it is, the dice, what can be done now and the
/// event log.
struct TurnPanel: View {
    @Environment(GameModel.self) private var model

    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            if let active = model.active {
                VStack(alignment: .leading, spacing: 2) {
                    Text("Turn").font(.caption).foregroundStyle(.secondary)
                    Text(active.name).font(.title2.bold())
                    if let bot = active.bot {
                        Label(bot.name, systemImage: "cpu")
                            .font(.caption)
                            .foregroundStyle(.secondary)
                    } else if active.isRemote {
                        Label("Network Player", systemImage: "network")
                            .font(.caption)
                            .foregroundStyle(.secondary)
                    }
                }
            }

            HStack {
                DiceView(dice: model.dice, rollCount: model.rollCount)
                Spacer()
                if !model.dice.isEmpty {
                    Text("= \(model.diceTotal)")
                        .font(.system(.title, design: .rounded).weight(.heavy))
                        .monospacedDigit()
                }
            }

            actions

            if let notice = model.notice {
                Label(notice, systemImage: "exclamationmark.triangle.fill")
                    .font(.callout)
                    .foregroundStyle(.red)
            }

            Divider()

            Text("Events").font(.headline)
            LogView(entries: model.log)
        }
        .padding()
    }

    @ViewBuilder
    private var actions: some View {
        if let active = model.active, active.isBot, model.phase != .gameOver {
            // A bot's turn: nothing to press, only to watch.
            HStack(spacing: 8) {
                ProgressView().controlSize(.small)
                Text(model.isBotThinking
                     ? AppLanguage.localized( "\(active.name) is thinking…")
                     : AppLanguage.localized( "\(active.name) is making a move…"))
                    .foregroundStyle(.secondary)
            }
        } else if let active = model.active, !active.isLocal, model.phase != .gameOver {
            // A person at another computer: their moves come over the network.
            HStack(spacing: 8) {
                ProgressView().controlSize(.small)
                Text(AppLanguage.localized("Waiting for \(active.name)…"))
                    .foregroundStyle(.secondary)
            }
        } else {
            humanActions
        }
    }

    @ViewBuilder
    private var humanActions: some View {
        switch model.phase {
        case .roll:
            VStack(alignment: .leading, spacing: 8) {
                Button {
                    model.rollDice(1)
                } label: {
                    Label("Roll 1 Die", systemImage: "die.face.3")
                        .frame(maxWidth: .infinity)
                }
                .keyboardShortcut("1", modifiers: [])
                .buttonStyle(.borderedProminent)

                Button {
                    model.rollDice(2)
                } label: {
                    Label("Roll 2 Dice", systemImage: "dice")
                        .frame(maxWidth: .infinity)
                }
                .keyboardShortcut("2", modifiers: [])
                .disabled(!model.canRollTwo)

                if !model.canRollTwo {
                    Text("Two dice need the Railway Station.")
                        .font(.caption)
                        .foregroundStyle(.secondary)
                }
            }
            .controlSize(.large)
        case .rerollDecision:
            Text("Radio Tower: keep the roll or roll again.")
                .foregroundStyle(.secondary)
        case .businessSwap:
            Text("Business Center: choose cards to swap.")
                .foregroundStyle(.secondary)
        case .build:
            VStack(alignment: .leading, spacing: 8) {
                Text(model.buyable.isEmpty
                     ? AppLanguage.localized( "Not enough coins to build anything.")
                     : AppLanguage.localized( "Click a card in the market or a landmark on your table to build it."))
                    .font(.callout)
                    .foregroundStyle(.secondary)
                    .fixedSize(horizontal: false, vertical: true)
                Button {
                    model.pass()
                } label: {
                    Label("Build Nothing", systemImage: "arrow.uturn.right")
                        .frame(maxWidth: .infinity)
                }
                .keyboardShortcut(.return, modifiers: .command)
                .buttonStyle(.borderedProminent)
                .controlSize(.large)
            }
        case .gameOver:
            EmptyView()
        }
    }
}

/// The events of the game, newest at the bottom.
struct LogView: View {
    let entries: [GameModel.LogEntry]

    var body: some View {
        ScrollViewReader { proxy in
            ScrollView {
                LazyVStack(alignment: .leading, spacing: 4) {
                    ForEach(entries) { entry in
                        row(entry).id(entry.id)
                    }
                }
                .frame(maxWidth: .infinity, alignment: .leading)
            }
            .onChange(of: entries.last?.id) { _, last in
                guard let last else { return }
                withAnimation { proxy.scrollTo(last, anchor: .bottom) }
            }
        }
    }

    @ViewBuilder
    private func row(_ entry: GameModel.LogEntry) -> some View {
        switch entry.style {
        case .turn:
            Text(entry.text)
                .font(.callout.bold())
                .padding(.top, 6)
        case .win:
            Text(entry.text).font(.callout.bold()).foregroundStyle(.orange)
        case .warning:
            Text(entry.text).font(.callout).foregroundStyle(.red)
        case .income:
            Text(entry.text).font(.callout).foregroundStyle(.green)
        case .payment:
            Text(entry.text).font(.callout).foregroundStyle(.pink)
        default:
            Text(entry.text).font(.callout)
        }
    }
}
