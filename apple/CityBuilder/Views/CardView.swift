import SwiftUI

/// A temporary card face drawn from the card's data: color, name, the dice
/// that activate it and the price. No pictures needed.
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

    private var width: CGFloat { style == .full ? 128 : 96 }
    private var height: CGFloat { style == .full ? 176 : 112 }

    var body: some View {
        VStack(spacing: 0) {
            header
            VStack(spacing: style == .full ? 6 : 3) {
                Text(card.name)
                    .font(style == .full ? .callout.weight(.semibold) : .caption.weight(.semibold))
                    .multilineTextAlignment(.center)
                    .lineLimit(2)
                    .minimumScaleFactor(0.75)
                if style == .full {
                    Text(card.details)
                        .font(.system(size: 10))
                        .foregroundStyle(.secondary)
                        .multilineTextAlignment(.center)
                        .lineLimit(5)
                        .minimumScaleFactor(0.8)
                }
                Spacer(minLength: 0)
                footer
            }
            .padding(.horizontal, 6)
            .padding(.vertical, style == .full ? 6 : 4)
        }
        .frame(width: width, height: height)
        .background(.background, in: shape)
        .overlay(shape.strokeBorder(card.tint.opacity(faded ? 0.35 : 1), lineWidth: 2))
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
        RoundedRectangle(cornerRadius: style == .full ? 10 : 8, style: .continuous)
    }

    private var header: some View {
        HStack(spacing: 4) {
            Image(systemName: card.symbol)
            Spacer(minLength: 0)
            Text(card.isLandmark ? "★" : card.rollText)
                .font(.system(style == .full ? .title3 : .callout, design: .rounded).weight(.heavy))
                .monospacedDigit()
        }
        .font(style == .full ? .callout : .caption)
        .foregroundStyle(.white)
        .padding(.horizontal, 8)
        .frame(height: style == .full ? 34 : 24)
        .frame(maxWidth: .infinity)
        .background(card.tint)
        .clipShape(UnevenRoundedRectangle(
            topLeadingRadius: style == .full ? 10 : 8,
            topTrailingRadius: style == .full ? 10 : 8,
            style: .continuous
        ))
    }

    private var footer: some View {
        HStack(spacing: 4) {
            if style == .full {
                Text(card.whenText)
                    .font(.system(size: 9))
                    .foregroundStyle(.secondary)
                    .lineLimit(1)
            }
            Spacer(minLength: 0)
            Text("\(card.price) 🪙")
                .font((style == .full ? Font.caption : Font.caption2).weight(.bold))
                .monospacedDigit()
        }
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
