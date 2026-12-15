import SwiftUI

/// A card face drawn from the card's data: color, the dice that activate it,
/// the card's picture, name, description and price.
struct CardView: View {
    enum Style { case full, compact }

    let card: Card
    var style: Style = .full
    /// Copies owned; shown as "×2" when more than one.
    var count: Int = 1
    /// A small label in the corner, such as the copies left in the market.
    var badge: String?
    /// An unbuilt landmark or a sold out card.
    var faded = false
    /// The last roll activated this card.
    var activated = false

    private var isFull: Bool { style == .full }
    private var width: CGFloat { isFull ? 128 : 96 }
    private var height: CGFloat { isFull ? 250 : 150 }

    var body: some View {
        VStack(spacing: 0) {
            header
            picture
            if isFull {
                Text(card.details)
                    .font(.system(size: 10, weight: .medium))
                    .multilineTextAlignment(.center)
                    .lineLimit(4)
                    .minimumScaleFactor(0.8)
                    .padding(.horizontal, 6)
                    .padding(.top, 6)
            }
            Spacer(minLength: 0)
            footer
        }
        .foregroundStyle(.white)
        .frame(width: width, height: height)
        .background(card.tint, in: shape)
        .clipShape(shape)
        .overlay(shape.strokeBorder(.black.opacity(0.18), lineWidth: 2))
        .overlay {
            if activated {
                shape.strokeBorder(Color.yellow, lineWidth: 4)
                    .shadow(color: .yellow.opacity(0.8), radius: 6)
            }
        }
        .overlay(alignment: .topTrailing) { countLabel }
        .saturation(faded ? 0 : 1)
        .opacity(faded ? 0.55 : 1)
        .compositingGroup()
        .shadow(color: .black.opacity(0.15), radius: 2, y: 1)
        .help("\(card.name): \(card.details)")
        .accessibilityElement(children: .ignore)
        .accessibilityLabel(card.name)
        .accessibilityValue(count > 1 ? "×\(count)" : "")
        .accessibilityHint(card.details)
    }

    private var shape: RoundedRectangle {
        RoundedRectangle(cornerRadius: isFull ? 12 : 9, style: .continuous)
    }

    /// The dice that activate the card, then its symbol and name, as on the Qt cards.
    private var header: some View {
        VStack(spacing: isFull ? 1 : 0) {
            Text(card.isLandmark ? "★" : card.rollText)
                .font(.system(isFull ? .headline : .caption, design: .rounded).weight(.heavy))
                .monospacedDigit()
            HStack(spacing: 3) {
                Image(systemName: card.symbol)
                    .font(isFull ? .caption : .system(size: 8))
                Text(card.name)
                    .font(isFull ? .callout.weight(.bold) : .system(size: 10, weight: .bold))
                    .lineLimit(1)
                    .minimumScaleFactor(0.6)
            }
        }
        .padding(.horizontal, 5)
        .padding(.vertical, isFull ? 5 : 3)
        .frame(maxWidth: .infinity)
    }

    /// The card's art, square and as wide as the card.
    private var picture: some View {
        Image(card.imageName)
            .resizable()
            .scaledToFill()
            .frame(width: width, height: width)
            .clipped()
            .accessibilityHidden(true)
    }

    private var footer: some View {
        HStack(spacing: 4) {
            if isFull {
                Text(card.whenText)
                    .font(.system(size: 9, weight: .medium))
                    .opacity(0.85)
                    .lineLimit(1)
            }
            Spacer(minLength: 0)
            Text("\(card.price) 🪙")
                .font((isFull ? Font.caption : Font.caption2).weight(.bold))
                .monospacedDigit()
        }
        .padding(.horizontal, 7)
        .padding(.bottom, isFull ? 6 : 4)
    }

    @ViewBuilder
    private var countLabel: some View {
        if let badge {
            Text(badge)
                .font(.caption2.weight(.bold))
                .padding(.horizontal, 5)
                .padding(.vertical, 2)
                .background(.thinMaterial, in: Capsule())
                .offset(x: 4, y: -6)
        } else if count > 1 {
            Text("×\(count)")
                .font(.caption.weight(.heavy))
                .foregroundStyle(.white)
                .padding(.horizontal, 6)
                .padding(.vertical, 2)
                .background(card.tint, in: Capsule())
                .overlay(Capsule().strokeBorder(.white, lineWidth: 1.5))
                .offset(x: 6, y: -8)
        }
    }
}

#Preview {
    HStack {
        CardView(card: Card.all[4], count: 1, badge: "6")
        CardView(card: Card.all[16], activated: true)
        CardView(card: Card.all[0], faded: true)
        CardView(card: Card.all[13], style: .compact, count: 3)
    }
    .padding(30)
}
