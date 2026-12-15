import SwiftUI

/// A card the active player may build: a click asks to confirm, so a stray
/// click does not spend coins.
struct BuildableCard: View {
    @Environment(GameModel.self) private var model
    @State private var confirming = false
    @State private var hovering = false

    let card: Card
    var style: CardView.Style = .full
    var count = 1
    var badge: String?
    var faded = false
    var activated = false

    private var enabled: Bool { model.canBuy(card) }

    var body: some View {
        // Not .disabled: that would dim every card the player cannot afford.
        Button {
            if enabled { confirming = true }
        } label: {
            CardView(card: card, style: style, count: count, badge: badge, faded: faded, activated: activated)
        }
        .buttonStyle(.plain)
        .overlay {
            if enabled {
                RoundedRectangle(cornerRadius: style == .full ? 13 : 11, style: .continuous)
                    .strokeBorder(Color.accentColor, style: StrokeStyle(lineWidth: hovering ? 3 : 2, dash: [6, 4]))
                    .padding(-4)
            }
        }
        .scaleEffect(enabled && hovering ? 1.04 : 1)
        .animation(.spring(duration: 0.2), value: hovering)
        .onHover { hovering = $0 }
        .popover(isPresented: $confirming, arrowEdge: .bottom) {
            VStack(alignment: .leading, spacing: 10) {
                Text(card.name).font(.headline)
                Text(card.details)
                    .font(.callout)
                    .foregroundStyle(.secondary)
                    .fixedSize(horizontal: false, vertical: true)
                HStack {
                    Button("Cancel", role: .cancel) { confirming = false }
                        .keyboardShortcut(.cancelAction)
                    Spacer()
                    Button(AppLanguage.localized("Build for \(card.price) 🪙")) {
                        confirming = false
                        model.buy(card)
                    }
                    .buttonStyle(.borderedProminent)
                    .keyboardShortcut(.defaultAction)
                }
            }
            .padding()
            .frame(width: 260)
        }
    }
}
