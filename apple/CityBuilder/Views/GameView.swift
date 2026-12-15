import SwiftUI

/// The table: the market on top, the players' tables below, the turn panel on
/// the right. Dialogs open for the Radio Tower and the Business Center.
struct GameView: View {
    @Environment(GameModel.self) private var model
    /// View > Fit Table to Window: the whole table scaled into the window
    /// instead of scrolling.
    @AppStorage(GameView.fitToWindowKey) private var fitToWindow = false
    /// The turn passed while a card was flying: scroll once it lands.
    @State private var scrollAfterFlight = false

    static let fitToWindowKey = "fitTableToWindow"

    private var columns: Int { model.players.count == 3 ? 3 : 2 }

    var body: some View {
        HStack(spacing: 0) {
            Group {
                if fitToWindow {
                    FitToWindow { table }
                } else {
                    scrollingTable
                }
            }
            .frame(maxWidth: .infinity, maxHeight: .infinity)

            Divider()

            TurnPanel()
                .frame(width: 300)
                .background(.background.secondary)
        }
        .sheet(isPresented: dialog(.rerollDecision)) {
            RerollDialog()
        }
        .sheet(isPresented: dialog(.businessSwap)) {
            SwapDialog()
        }
        .overlay {
            if model.phase == .gameOver {
                VictoryView()
                    .transition(.opacity.combined(with: .scale(scale: 0.9)))
            }
        }
        .animation(.easeInOut(duration: 0.3), value: model.phase == .gameOver)
    }

    /// The market and the players' tables.
    private var table: some View {
        VStack(alignment: .leading, spacing: 16) {
            MarketView()
            BoardColumns(columns: columns, spacing: 14) {
                ForEach(model.players) { player in
                    PlayerBoardView(player: player)
                        .id(player.id)
                }
            }
        }
        .padding()
        // In the content, so the flight scrolls and scales with the cards.
        .overlayPreferenceValue(CardSpotKey.self) { spots in
            CardFlightLayer(spots: spots)
        }
    }

    /// The table at its natural size, scrolling when it does not fit.
    private var scrollingTable: some View {
        ScrollViewReader { proxy in
            ScrollView {
                table
            }
            // With four players some tables are below the fold: show the
            // new player's table when the turn passes, after the bought
            // card has landed on the last player's table.
            .onChange(of: model.activePlayer) { _, active in
                if model.flights.isEmpty {
                    withAnimation { proxy.scrollTo(active, anchor: .bottom) }
                } else {
                    scrollAfterFlight = true
                }
            }
            .onChange(of: model.flights.isEmpty) { _, landed in
                guard landed, scrollAfterFlight else { return }
                scrollAfterFlight = false
                withAnimation { proxy.scrollTo(model.activePlayer, anchor: .bottom) }
            }
        }
    }

    /// Shown while a person's game is in the phase; the dialog itself decides
    /// how to leave it. Bots decide without dialogs.
    private func dialog(_ phase: GameModel.Phase) -> Binding<Bool> {
        Binding(get: { model.phase == phase && model.isHumanTurn }, set: { _ in })
    }
}

/// Radio Tower: keep the roll or throw the dice again.
struct RerollDialog: View {
    @Environment(GameModel.self) private var model

    var body: some View {
        VStack(spacing: 20) {
            Label("Radio Tower", systemImage: "antenna.radiowaves.left.and.right")
                .font(.title2.bold())
            if let active = model.active {
                Text("\(active.name) rolled \(model.diceTotal). Keep the roll or roll again?")
                    .multilineTextAlignment(.center)
            }
            DiceView(dice: model.dice, rollCount: model.rollCount, size: 64)
            HStack {
                Button("Keep") { model.keepRoll() }
                    .keyboardShortcut(.defaultAction)
                Button("Roll Again") { model.reroll() }
            }
            .controlSize(.large)
        }
        .padding(30)
        .frame(width: 380)
        .interactiveDismissDisabled()
    }
}

/// Business Center: give one of your establishments for one of an opponent's.
struct SwapDialog: View {
    @Environment(GameModel.self) private var model
    @State private var opponent: Int?
    @State private var give: Card?
    @State private var take: Card?

    private var opponents: [GameModel.Player] {
        let ids = Set(model.swapChoices.map(\.opponent))
        return model.players.filter { ids.contains($0.id) }
    }

    private var chosenOpponent: Int? { opponent ?? opponents.first?.id }

    private var giveOptions: [Card] {
        var seen = Set<Card>()
        return model.swapChoices
            .filter { $0.opponent == chosenOpponent }
            .map(\.give)
            .filter { seen.insert($0).inserted }
            .sorted { $0.id < $1.id }
    }

    private var takeOptions: [Card] {
        var seen = Set<Card>()
        return model.swapChoices
            .filter { $0.opponent == chosenOpponent && (give == nil || $0.give == give) }
            .map(\.take)
            .filter { seen.insert($0).inserted }
            .sorted { $0.id < $1.id }
    }

    private var choice: GameModel.SwapChoice? {
        guard let chosenOpponent, let give, let take else { return nil }
        let choice = GameModel.SwapChoice(opponent: chosenOpponent, give: give, take: take)
        return model.swapChoices.contains(choice) ? choice : nil
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            Label("Business Center", systemImage: "arrow.left.arrow.right")
                .font(.title2.bold())
            Text("Swap one of your establishments for an opponent's one. Purple cards and landmarks cannot be swapped.")
                .foregroundStyle(.secondary)
                .fixedSize(horizontal: false, vertical: true)

            Picker("Opponent", selection: Binding(get: { chosenOpponent ?? -1 }, set: { opponent = $0; take = nil })) {
                ForEach(opponents) { player in
                    Text(player.name).tag(player.id)
                }
            }
            .pickerStyle(.segmented)

            Text("You give").font(.headline)
            cardRow(giveOptions, selection: $give, owner: model.active)

            Text("You take").font(.headline)
            cardRow(takeOptions, selection: $take, owner: model.players.first { $0.id == chosenOpponent })

            HStack {
                Button("Don't Swap") { model.declineSwap() }
                    .keyboardShortcut(.cancelAction)
                Spacer()
                Button("Swap") {
                    if let choice { model.swap(choice) }
                }
                .buttonStyle(.borderedProminent)
                .keyboardShortcut(.defaultAction)
                .disabled(choice == nil)
            }
            .controlSize(.large)
        }
        .padding(24)
        .frame(width: 640)
        .interactiveDismissDisabled()
    }

    private func cardRow(_ cards: [Card], selection: Binding<Card?>, owner: GameModel.Player?) -> some View {
        ScrollView(.horizontal) {
            HStack(spacing: 10) {
                ForEach(cards) { card in
                    Button {
                        selection.wrappedValue = card
                        // A new card to give can rule out the card to take.
                        if let take, !takeOptions.contains(take) {
                            self.take = nil
                        }
                    } label: {
                        CardView(card: card, style: .compact, count: owner?.count(card) ?? 1)
                            .overlay {
                                if selection.wrappedValue == card {
                                    RoundedRectangle(cornerRadius: 8, style: .continuous)
                                        .strokeBorder(Color.accentColor, lineWidth: 4)
                                }
                            }
                    }
                    .buttonStyle(.plain)
                    .accessibilityAddTraits(selection.wrappedValue == card ? .isSelected : [])
                }
            }
            .padding(.vertical, 10)
            .padding(.horizontal, 8)
        }
    }
}

/// The end of the game: the winner and the final standings.
struct VictoryView: View {
    @Environment(GameModel.self) private var model

    private var standings: [GameModel.Player] {
        model.players.sorted {
            ($0.id == model.winner ? 1 : 0, $0.landmarksBuilt, $0.coins) > ($1.id == model.winner ? 1 : 0, $1.landmarksBuilt, $1.coins)
        }
    }

    var body: some View {
        ZStack {
            Rectangle().fill(.black.opacity(0.35)).ignoresSafeArea()

            VStack(spacing: 18) {
                Image(systemName: "trophy.fill")
                    .font(.system(size: 64))
                    .foregroundStyle(.yellow)
                    .symbolEffect(.bounce, value: model.winner)
                if let winner = model.winner, model.players.indices.contains(winner) {
                    Text("\(model.players[winner].name) wins!")
                        .font(.largeTitle.bold())
                    Text("All four landmarks are built.")
                        .foregroundStyle(.secondary)
                }

                Grid(alignment: .leading, horizontalSpacing: 24, verticalSpacing: 8) {
                    GridRow {
                        Text("Player")
                        Text("Landmarks")
                        Text("Coins")
                    }
                    .font(.caption)
                    .foregroundStyle(.secondary)
                    ForEach(standings) { player in
                        GridRow {
                            Text(player.name).bold(player.id == model.winner)
                            Text("\(player.landmarksBuilt) / \(Card.landmarks.count)")
                            Text("\(player.coins) 🪙")
                        }
                        .monospacedDigit()
                    }
                }
                .padding()
                .background(.background.secondary, in: RoundedRectangle(cornerRadius: 10))

                HStack {
                    Button("New Game") { model.leave() }
                    // The host starts the next game for everyone at the table.
                    if model.role != .client {
                        Button("Play Again") { model.restart() }
                            .buttonStyle(.borderedProminent)
                            .keyboardShortcut(.defaultAction)
                    }
                }
                .controlSize(.large)
            }
            .padding(36)
            .background(.regularMaterial, in: RoundedRectangle(cornerRadius: 20, style: .continuous))
            .shadow(radius: 20)
        }
    }
}
