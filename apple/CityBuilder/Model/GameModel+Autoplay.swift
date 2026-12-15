#if DEBUG
import Foundation

/// Debug builds only: plays random legal moves, to reach a dialog quickly.
///
///     CityBuilder -autoplay reroll    (or swap, or win)
extension GameModel {
    enum AutoplayTarget: String {
        case reroll, swap, win

        var phase: Phase {
            switch self {
            case .reroll: .rerollDecision
            case .swap: .businessSwap
            case .win: .gameOver
            }
        }
    }

    static var autoplayTarget: AutoplayTarget? {
        UserDefaults.standard.string(forKey: "autoplay").flatMap(AutoplayTarget.init(rawValue:))
    }

    func autoplay(until target: AutoplayTarget, names: [String], maxSteps: Int = 50_000) {
        for attempt in 0..<20 {
            start(names: names, seed: UInt64(attempt))
            for _ in 0..<maxSteps where phase != target.phase {
                guard playRandomMove(toward: target) else { break }
                // No table is shown yet: the cards land at once.
                flights.forEach(land)
            }
            if phase == target.phase { return }
        }
    }

    /// One random legal move; false at the end of the game.
    private func playRandomMove(toward target: AutoplayTarget) -> Bool {
        switch phase {
        case .roll:
            rollDice(canRollTwo && Bool.random() ? 2 : 1)
        case .rerollDecision:
            keepRoll()
        case .businessSwap:
            declineSwap()
        case .build:
            // The card that opens the wanted dialog first, then any purple
            // card or landmark.
            let key = target == .reroll ? "RadioTower" : "BusinessCenter"
            if let card = buyable.first(where: { $0.key == key }) {
                buy(card)
            } else if target == .reroll, Bool.random() {
                pass() // save up for the Radio Tower
            } else if let card = buyable.first(where: { $0.color == .Purple || ($0.isLandmark && target == .win) }) {
                buy(card)
            } else if let card = buyable.randomElement(), Bool.random() {
                buy(card)
            } else {
                pass()
            }
        case .gameOver:
            return false
        }
        return true
    }
}
#endif
