import SwiftUI

/// Where a card sits on the table, so a bought or swapped card can fly between them.
enum CardSpot: Hashable {
    /// The card in the market.
    case market(card: Int)
    /// The card on a player's table.
    case table(player: Int, card: Int)
    /// A player's whole table, if the card's place on it is not laid out.
    case board(player: Int)
}

struct CardSpotKey: PreferenceKey {
    static let defaultValue: [CardSpot: Anchor<CGRect>] = [:]

    static func reduce(value: inout [CardSpot: Anchor<CGRect>], nextValue: () -> [CardSpot: Anchor<CGRect>]) {
        value.merge(nextValue()) { $1 }
    }
}

extension View {
    /// Reports the view's bounds as the spot, for the card flight.
    func cardSpot(_ spot: CardSpot) -> some View {
        anchorPreference(key: CardSpotKey.self, value: .bounds) { [spot: $0] }
    }
}

/// Draws the cards flying over the view that reports the spots: a bought one
/// from the market to the buyer's table, swapped ones between two tables.
struct CardFlightLayer: View {
    @Environment(GameModel.self) private var model
    let spots: [CardSpot: Anchor<CGRect>]

    var body: some View {
        GeometryReader { proxy in
            ForEach(model.flights) { flight in
                FlyingCardRun(flight: flight, from: from(flight, in: proxy), to: to(flight, in: proxy))
            }
        }
        .allowsHitTesting(false)
        .accessibilityHidden(true)
    }

    private func from(_ flight: GameModel.Flight, in proxy: GeometryProxy) -> CGRect? {
        guard let player = flight.from else {
            return spots[.market(card: flight.card.id)].map { proxy[$0] }
        }
        return rect(of: flight.card, on: player, in: proxy)
    }

    private func to(_ flight: GameModel.Flight, in proxy: GeometryProxy) -> CGRect? {
        rect(of: flight.card, on: flight.player, in: proxy)
    }

    /// The card's place on the table, or the middle of the table if it has none.
    private func rect(of card: Card, on player: Int, in proxy: GeometryProxy) -> CGRect? {
        spots[.table(player: player, card: card.id)].map { proxy[$0] }
            ?? spots[.board(player: player)].map { proxy[$0] }.map(Self.landingRect(on:))
    }

    /// A compact card's place in the middle of a table.
    private static func landingRect(on board: CGRect) -> CGRect {
        CGRect(x: board.midX - 48, y: board.midY - 75, width: 96, height: 150)
    }
}

/// One flight: starts on appear and tells the model when the card lands.
private struct FlyingCardRun: View {
    @Environment(GameModel.self) private var model
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @State private var progress = 0.0

    let flight: GameModel.Flight
    let from: CGRect?
    let to: CGRect?

    var body: some View {
        ZStack {
            // A landmark is built on the buyer's own table: nothing to fly.
            if let from, let to, !reduceMotion {
                FlyingCard(card: flight.card, from: from, to: to, isSwap: flight.isSwap, progress: progress)
            }
        }
        .onAppear {
            guard from != nil, to != nil, !reduceMotion else {
                model.land(flight)
                return
            }
            let duration = flight.isSwap ? 0.9 : 0.75
            withAnimation(.timingCurve(0.45, 0, 0.25, 1, duration: duration).delay(flight.delay)) {
                progress = 1
            } completion: {
                model.land(flight)
            }
        }
    }
}

/// The card along its path: it lifts off in an arc and turns a little. From
/// the market it shrinks from the full face to the table's compact one; in a
/// swap it keeps the compact face and the two cards pass on opposite sides.
private struct FlyingCard: View, Animatable {
    let card: Card
    let from: CGRect
    let to: CGRect
    let isSwap: Bool
    var progress: Double

    var animatableData: Double {
        get { progress }
        set { progress = newValue }
    }

    private static let fullSize = CGSize(width: 128, height: 250)
    private static let compactSize = CGSize(width: 96, height: 150)

    var body: some View {
        let t = progress
        let lift = sin(.pi * t)
        let size = CGSize(width: lerp(from.width, to.width, t), height: lerp(from.height, to.height, t))
        // The full face gives way to the compact one in the middle of the flight.
        let compact = isSwap ? 1 : smoothstep(0.25, 0.75, t)

        ZStack {
            CardView(card: card)
                .scaleEffect(fit(Self.fullSize, in: size))
                .opacity(1 - compact)
            CardView(card: card, style: .compact)
                .scaleEffect(fit(Self.compactSize, in: size))
                .opacity(compact)
        }
        .frame(width: size.width, height: size.height)
        .scaleEffect(1 + 0.15 * lift)
        .rotationEffect(.degrees(-7 * lift))
        .shadow(color: .black.opacity(0.35 * lift), radius: 14 * lift, y: 10 * lift)
        .position(point(at: t))
    }

    /// A quadratic curve: from the market it rises above both ends; in a swap
    /// it bows to one side of the straight line, so the two cards do not meet.
    private func point(at t: Double) -> CGPoint {
        let start = CGPoint(x: from.midX, y: from.midY)
        let end = CGPoint(x: to.midX, y: to.midY)
        let control = isSwap ? sideControl(start, end)
                             : CGPoint(x: (start.x + end.x) / 2, y: min(start.y, end.y) - 90)
        let u = 1 - t
        return CGPoint(
            x: u * u * start.x + 2 * u * t * control.x + t * t * end.x,
            y: u * u * start.y + 2 * u * t * control.y + t * t * end.y
        )
    }

    /// A point beside the middle of the line, on the same hand of the way every
    /// card goes: the two cards of a swap go opposite ways, so they pass on
    /// opposite sides. A short line still gets a wide bow.
    private func sideControl(_ start: CGPoint, _ end: CGPoint) -> CGPoint {
        let dx = end.x - start.x
        let dy = end.y - start.y
        let length = max(hypot(dx, dy), 1)
        let offset = max(110, length * 0.35)
        return CGPoint(x: (start.x + end.x) / 2 - dy / length * offset,
                       y: (start.y + end.y) / 2 + dx / length * offset)
    }

    private func fit(_ natural: CGSize, in size: CGSize) -> CGFloat {
        min(size.width / natural.width, size.height / natural.height)
    }

    private func lerp(_ a: CGFloat, _ b: CGFloat, _ t: Double) -> CGFloat {
        a + (b - a) * t
    }

    private func smoothstep(_ edge0: Double, _ edge1: Double, _ x: Double) -> Double {
        let t = min(max((x - edge0) / (edge1 - edge0), 0), 1)
        return t * t * (3 - 2 * t)
    }
}

/// A short bounce when a bought or swapped card lands on the table.
struct LandingBounce: ViewModifier {
    let trigger: Int

    func body(content: Content) -> some View {
        content.keyframeAnimator(initialValue: 1.0, trigger: trigger) { content, scale in
            content.scaleEffect(scale)
        } keyframes: { _ in
            SpringKeyframe(1.16, duration: 0.12)
            SpringKeyframe(1.0, duration: 0.35, spring: .bouncy)
        }
    }
}
