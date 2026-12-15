import SwiftUI

/// The establishments for sale, in activation order.
struct MarketView: View {
    @Environment(GameModel.self) private var model

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            Label("Market", systemImage: "storefront.fill")
                .font(.title3.bold())

            LazyVGrid(columns: [GridItem(.adaptive(minimum: 128, maximum: 140), spacing: 12)], spacing: 14) {
                ForEach(Card.establishments) { card in
                    let left = model.supply.indices.contains(card.id) ? model.supply[card.id] : 0
                    VStack(spacing: 4) {
                        BuildableCard(card: card, faded: left == 0)
                            .cardSpot(.market(card: card.id))
                        Text("\(left) left")
                            .font(.caption)
                            .foregroundStyle(left == 0 ? .red : .secondary)
                            .monospacedDigit()
                    }
                }
            }
        }
        .padding()
        .background(.background.secondary, in: RoundedRectangle(cornerRadius: 14, style: .continuous))
    }
}
