import CBCGBridge
import Foundation
import SwiftUI

/// The core's bridge namespace, cbcg::bridge.
typealias Core = cbcg.bridge

nonisolated enum AppLanguage {
    static let supported = ["en", "ar", "zh", "fr", "ru", "es"]

    static var identifier: String {
        let saved = UserDefaults.standard.string(forKey: "interfaceLanguage")
        let system = Locale.preferredLanguages.first.map { String($0.prefix(2)) } ?? "en"
        return saved ?? (supported.contains(system) ? system : "en")
    }

    static var locale: Locale { Locale(identifier: identifier) }

    /// The .lproj bundle of the selected language. `String(localized:locale:)`
    /// uses `locale` only for formatting and picks the translation from the
    /// system language, so the lookup has to go to this bundle instead.
    static var bundle: Bundle {
        let language = identifier
        if let path = Bundle.main.path(forResource: language, ofType: "lproj"),
           let bundle = Bundle(path: path) {
            return bundle
        }
        return .main
    }

    static func localized(_ value: String.LocalizationValue) -> String {
        String(localized: value, bundle: bundle, locale: locale)
    }
}

/// A card of the base game. Numbers come from the core; the name and the
/// description come from the String Catalog, under "card.<key>.name" and
/// "card.<key>.description".
struct Card: Identifiable, Hashable, Sendable {
    let id: Int

    static let all: [Card] = (0..<Int(Core.cardCount())).map(Card.init(id:))
    static let landmarks: [Card] = all.filter(\.isLandmark)
    static let establishments: [Card] = all.filter { !$0.isLandmark }

    var key: String { String(cString: Core.cardKey(Int32(id))) }
    var color: Core.CardColor { Core.cardColor(Int32(id)) }
    var type: Core.CardType { Core.cardType(Int32(id)) }
    var price: Int { Int(Core.cardPrice(Int32(id))) }
    var rollMin: Int { Int(Core.cardRollMin(Int32(id))) }
    var rollMax: Int { Int(Core.cardRollMax(Int32(id))) }
    var isLandmark: Bool { Core.isLandmark(Int32(id)) }
    var isSwappable: Bool { Core.isSwappable(Int32(id)) }

    var name: String { Self.localized("card.\(key).name") }
    var details: String { Self.localized("card.\(key).description") }

    /// The card's picture in Assets.xcassets, the same art as images/ of the Qt app.
    var imageName: String { "card\(key)" }

    /// "5" or "9–10"; empty for landmarks.
    var rollText: String {
        if isLandmark { return "" }
        return rollMin == rollMax ? "\(rollMin)" : "\(rollMin)–\(rollMax)"
    }

    var tint: Color {
        switch color {
        case .Red: Color(red: 0.84, green: 0.22, blue: 0.20)
        case .Green: Color(red: 0.20, green: 0.62, blue: 0.30)
        case .Blue: Color(red: 0.16, green: 0.45, blue: 0.82)
        case .Purple: Color(red: 0.52, green: 0.28, blue: 0.70)
        default: Color(red: 0.85, green: 0.58, blue: 0.12)
        }
    }

    /// The symbol of the card's type, as an SF Symbol.
    var symbol: String {
        switch type {
        case .Agricultural: "leaf.fill"
        case .Farm: "pawprint.fill"
        case .Shop: "bag.fill"
        case .Dining: "cup.and.saucer.fill"
        case .Mining: "gearshape.fill"
        case .Production: "building.2.fill"
        case .Fruit: "basket.fill"
        case .Major: "star.fill"
        default: "building.columns.fill"
        }
    }

    /// When the card pays, for the card face.
    var whenText: String {
        switch color {
        case .Blue: AppLanguage.localized("Anyone's turn")
        case .Green, .Purple: AppLanguage.localized("Your turn")
        case .Red: AppLanguage.localized("Others' turns")
        default: AppLanguage.localized("Landmark")
        }
    }

    /// Resolves the card's catalog key using the language selected in Settings.
    private static func localized(_ key: String) -> String {
        AppLanguage.localized(String.LocalizationValue(key))
    }
}
