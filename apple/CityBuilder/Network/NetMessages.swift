import CBCGBridge
import Foundation

/// The lines the host and the clients send each other, as the Qt app writes
/// them (net/netmessages.h there), so a Mac and a Windows or Linux computer
/// play together. Each line is a word for its kind, then its words separated
/// by single spaces:
///
///     client -> host
///       hello <version> <token or -> <name>      the first line; the token comes back after a lost connection
///       cmd <command>                            a command of the client's player (cbcg::protocol)
///       sync                                     the client lost track: send the state
///       bye                                      the client leaves
///
///     host -> client
///       welcome <seat> <token>                   the client sits at the seat
///       refused <version|full|started>           no seat for the client
///       lobby <seats>                            who sits where before the game
///       start <seat> <seats> <state>             a new game
///       state <seat> <seats> <state>             the game so far, after a lost connection or track
///       turn <turn>                              a command the host accepted (cbcg::protocol)
///       rejected <reason>                        the client's command was refused (cbcg::RejectReason)
///       away <seat>                              the player lost the connection
///       bot <seat> <level>                       a bot plays for the player who is away
///       back <seat>                              the player is back
///       bye                                      the host closed the table
///
/// Both sides also send "ping" now and then; the connection drops it.
///
/// <seats> is the count, then a kind and a name for each seat. The kinds:
/// p a person, o an open seat (lobby only), b0 b1 b2 a bot of that level.
/// A name is one word, percent-encoded; "-" is an empty name.
enum NetMessages {
    /// The TCP port a host listens on unless told otherwise.
    static let defaultPort: UInt16 = 47820
    /// The UDP port hosts answer the finders on.
    static let discoveryPort: UInt16 = defaultPort + 1
    /// The text format of these lines.
    static let formatVersion = 1
    static let maxPlayers = 5
    static let minPlayers = 2

    /// The version a client says hello with: a change of either format keeps
    /// players of different versions apart.
    static var version: Int { formatVersion * 1000 + Int(Core.protocolVersion()) }

    /// A seat before the game: who sits there, or that it waits for a person.
    struct LobbySeat: Equatable, Sendable {
        var name: String
        var bot: GameModel.BotLevel?
        var open = false
    }

    static func words(_ line: String) -> [Substring] {
        line.split(separator: " ", omittingEmptySubsequences: false)
    }

    /// The words from `at` on, as one line again.
    static func rest(_ words: [Substring], from at: Int) -> String {
        at < words.count ? words[at...].joined(separator: " ") : ""
    }

    /// Everything but ASCII letters, digits, "." and "_" is encoded, as
    /// QUrl::toPercentEncoding(name, "", "-~") does, so "-" alone never is a name.
    static func encodeName(_ name: String) -> String {
        if name.isEmpty {
            return "-"
        }
        var out = ""
        for byte in name.utf8 {
            switch byte {
            case UInt8(ascii: "a")...UInt8(ascii: "z"), UInt8(ascii: "A")...UInt8(ascii: "Z"),
                 UInt8(ascii: "0")...UInt8(ascii: "9"), UInt8(ascii: "."), UInt8(ascii: "_"):
                out.append(Character(UnicodeScalar(byte)))
            default:
                out += String(format: "%%%02X", byte)
            }
        }
        return out
    }

    static func decodeName<S: StringProtocol>(_ word: S) -> String {
        if word == "-" {
            return ""
        }
        var bytes: [UInt8] = []
        var utf8 = Array(word.utf8)[...]
        while let byte = utf8.popFirst() {
            if byte == UInt8(ascii: "%"), utf8.count >= 2,
               let value = UInt8(String(decoding: utf8.prefix(2), as: UTF8.self), radix: 16) {
                bytes.append(value)
                utf8 = utf8.dropFirst(2)
            } else {
                bytes.append(byte)
            }
        }
        return String(String(decoding: bytes, as: UTF8.self).prefix(40))
    }

    /// A whole number in [min, max], or nil.
    static func decodeNumber<S: StringProtocol>(_ word: S, _ min: Int, _ max: Int) -> Int? {
        guard !word.hasPrefix("+"), let value = Int(word), value >= min, value <= max else { return nil }
        return value
    }

    /// "b0", "b1", "b2".
    static func botWord(_ level: GameModel.BotLevel) -> String {
        "b\(level.rawValue)"
    }

    static func decodeBot<S: StringProtocol>(_ word: S) -> GameModel.BotLevel? {
        guard word.count == 2, word.hasPrefix("b"), let level = Int(word.dropFirst()) else { return nil }
        return GameModel.BotLevel(rawValue: level)
    }

    static func encodeSeats(_ seats: [GameModel.Seat]) -> String {
        var line = String(seats.count)
        for seat in seats {
            line += " " + (seat.bot.map(botWord) ?? "p") + " " + encodeName(seat.name)
        }
        return line
    }

    /// Reads <seats> from `at` and moves `at` past them. A client's view: every
    /// person is remote, see markOwnSeat().
    static func decodeSeats(_ words: [Substring], at: inout Int) -> [GameModel.Seat]? {
        guard at < words.count, let count = decodeNumber(words[at], minPlayers, maxPlayers),
              at + 1 + 2 * count <= words.count else { return nil }
        at += 1
        var seats: [GameModel.Seat] = []
        for _ in 0..<count {
            let kind = words[at]
            var seat = GameModel.Seat(name: "", bot: nil)
            if kind == "p" {
                seat.remote = true
            } else if let level = decodeBot(kind) {
                seat.bot = level
            } else {
                return nil
            }
            seat.name = decodeName(words[at + 1])
            at += 2
            seats.append(seat)
        }
        return seats
    }

    /// Every person but the one at `seat` is at another computer.
    static func markOwnSeat(_ seats: [GameModel.Seat], _ seat: Int) -> [GameModel.Seat] {
        seats.enumerated().map { index, original in
            var marked = original
            if marked.bot == nil {
                marked.remote = index != seat
            }
            return marked
        }
    }

    static func encodeLobby(_ seats: [LobbySeat]) -> String {
        var line = String(seats.count)
        for seat in seats {
            let kind = seat.bot.map(botWord) ?? (seat.open ? "o" : "p")
            line += " " + kind + " " + encodeName(seat.name)
        }
        return line
    }

    static func decodeLobby(_ words: [Substring], at: inout Int) -> [LobbySeat]? {
        guard at < words.count, let count = decodeNumber(words[at], minPlayers, maxPlayers),
              at + 1 + 2 * count <= words.count else { return nil }
        at += 1
        var seats: [LobbySeat] = []
        for _ in 0..<count {
            let kind = words[at]
            var seat = LobbySeat(name: "", bot: nil)
            if kind == "o" {
                seat.open = true
            } else if let level = decodeBot(kind) {
                seat.bot = level
            } else if kind != "p" {
                return nil
            }
            seat.name = decodeName(words[at + 1])
            at += 2
            seats.append(seat)
        }
        return seats
    }

    /// The raw value of cbcg::RejectReason, as "rejected" carries it.
    static func rejectReason(_ value: Int) -> Core.RejectReason? {
        guard value >= 0, value <= Int(Core.RejectReason.InvalidSwap.rawValue) else { return nil }
        return Core.RejectReason(rawValue: UInt8(value))
    }
}
