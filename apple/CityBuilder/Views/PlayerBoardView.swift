import SwiftUI

/// One player's table: coins, the four landmarks and the establishments.
struct PlayerBoardView: View {
    @Environment(GameModel.self) private var model
    let player: GameModel.Player

    private var isActive: Bool { model.activePlayer == player.id && model.phase != .gameOver }

    /// The last roll activates the card for this player.
    private func activated(_ card: Card) -> Bool {
        guard !model.dice.isEmpty, model.phase != .roll, !card.isLandmark else { return false }
        guard (card.rollMin...card.rollMax).contains(model.diceTotal) else { return false }
        switch card.color {
        case .Blue: return true
        case .Green, .Purple: return isActive
        case .Red: return !isActive
        default: return false
        }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            header

            HStack(spacing: 8) {
                ForEach(Card.landmarks) { card in
                    Group {
                        if isActive && !player.has(card) {
                            BuildableCard(card: card, style: .compact, faded: true)
                        } else {
                            CardView(card: card, style: .compact, faded: !player.has(card))
                        }
                    }
                    .modifier(LandingBounce(trigger: model.landingCount(card, of: player.id)))
                }
            }

            CardGrid(minimum: 96, maximum: 104, spacing: 10, rowSpacing: 12, alignment: .leading) {
                ForEach(Card.establishments.filter { model.hasPlace(for: $0, on: player) }) { card in
                    // A card bought or swapped in keeps its place hidden until
                    // it flies in; one swapped away keeps its place until it
                    // has flown off.
                    let shown = model.shownCount(card, of: player)
                    CardView(card: card, style: .compact, count: max(shown, 1), activated: activated(card))
                        .opacity(shown == 0 ? 0 : 1)
                        .cardSpot(.table(player: player.id, card: card.id))
                        .modifier(LandingBounce(trigger: model.landingCount(card, of: player.id)))
                }
            }
            .padding(.top, 4)
            .animation(.default, value: player.cards)

            Spacer(minLength: 0)
        }
        .padding(12)
        .frame(maxWidth: .infinity, alignment: .topLeading)
        .background(
            RoundedRectangle(cornerRadius: 14, style: .continuous)
                .fill(isActive ? Color.accentColor.opacity(0.08) : Color.clear)
        )
        .overlay(
            RoundedRectangle(cornerRadius: 14, style: .continuous)
                .strokeBorder(isActive ? Color.accentColor : Color.secondary.opacity(0.25), lineWidth: isActive ? 2 : 1)
        )
        .cardSpot(.board(player: player.id))
    }

    private var icon: String {
        if player.isBot {
            return isActive ? "cpu.fill" : "cpu"
        }
        if player.isRemote {
            return "network"
        }
        return isActive ? "person.crop.circle.fill" : "person.crop.circle"
    }

    private var header: some View {
        HStack(spacing: 10) {
            Image(systemName: icon)
                .font(.title2)
                .foregroundStyle(isActive ? Color.accentColor : .secondary)
            VStack(alignment: .leading, spacing: 1) {
                Text(player.name).font(.headline)
                Group {
                    if let bot = player.bot {
                        Text("\(bot.name) · Landmarks: \(player.landmarksBuilt) of \(Card.landmarks.count)")
                    } else {
                        Text("Landmarks: \(player.landmarksBuilt) of \(Card.landmarks.count)")
                    }
                }
                .font(.caption)
                .foregroundStyle(.secondary)
            }
            Spacer()
            Text("\(player.coins) 🪙")
                .font(.title3.weight(.bold))
                .monospacedDigit()
                .contentTransition(.numericText(value: Double(player.coins)))
                .animation(.default, value: player.coins)
                .padding(.horizontal, 10)
                .padding(.vertical, 4)
                .background(.yellow.opacity(0.2), in: Capsule())
        }
    }
}
