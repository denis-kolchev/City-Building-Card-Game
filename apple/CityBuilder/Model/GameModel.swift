import CBCGBridge
import Foundation
import Observation

/// One game on one Mac: sends the players' commands to the core and keeps the
/// state the views show, updated after the events of each command. Computer
/// players move by themselves, a step at a time, so people can follow them.
@Observable
final class GameModel {
    /// A computer player's level; the bots live in the core (cbcg::Bot).
    nonisolated enum BotLevel: Int, CaseIterable, Hashable, Sendable {
        case easy, normal, hard

        var name: String {
            switch self {
            case .easy: AppLanguage.localized( "Easy Bot")
            case .normal: AppLanguage.localized( "Normal Bot")
            case .hard: AppLanguage.localized( "Hard Bot")
            }
        }
    }

    /// Who sits at the table before the game starts.
    struct Seat: Equatable {
        var name: String
        /// nil for a person.
        var bot: BotLevel?
    }

    enum Phase: Equatable {
        case roll
        case rerollDecision
        case businessSwap
        case build
        case gameOver
    }

    struct Player: Identifiable, Equatable {
        let id: Int
        let name: String
        /// nil for a person.
        let bot: BotLevel?
        var coins = 0
        /// Copies of each card, by card id.
        var cards: [Int] = Array(repeating: 0, count: Card.all.count)

        func count(_ card: Card) -> Int { cards[card.id] }
        func has(_ card: Card) -> Bool { count(card) > 0 }
        var landmarksBuilt: Int { Card.landmarks.filter(has).count }
        var isBot: Bool { bot != nil }
        var seat: Seat { Seat(name: name, bot: bot) }
    }

    struct LogEntry: Identifiable, Equatable {
        enum Style { case turn, dice, income, payment, build, swap, win, warning }

        let id: Int
        let style: Style
        let text: String
    }

    /// A card on its way to a player's table: bought in the market, or
    /// swapped at the Business Center. The table holds the new copy back until
    /// it lands, and keeps the place of a card that leaves until it is gone.
    struct Flight: Identifiable, Equatable {
        /// Given by the model when the flight starts.
        fileprivate(set) var id = 0
        /// Where the card lands.
        let player: Int
        let card: Card
        /// The player whose table the card leaves; nil for the market.
        var from: Int? = nil
        /// Seconds to wait before it takes off.
        var delay: Double = 0

        var isSwap: Bool { from != nil }
    }

    struct SwapChoice: Hashable {
        let opponent: Int
        let give: Card
        let take: Card
    }

    static let minPlayers = 2
    /// The core allows 5; the table is laid out for up to 4.
    static let maxPlayers = min(4, Int(Core.maxPlayers()))

    private(set) var isPlaying = false
    private(set) var players: [Player] = []
    private(set) var supply: [Int] = []
    private(set) var activePlayer = 0
    private(set) var phase: Phase = .roll
    /// The last roll: one or two dice; empty before the roll.
    private(set) var dice: [Int] = []
    /// Grows with every roll, so the dice can animate even on the same result.
    private(set) var rollCount = 0
    private(set) var winner: Int?
    private(set) var log: [LogEntry] = []
    /// Why the core refused the last command.
    var notice: String?
    /// The cards on their way to the players' tables.
    private(set) var flights: [Flight] = []
    /// Landings on each player's table, by player and card id: the card
    /// bounces when its count grows.
    private(set) var landings: [Int: [Int: Int]] = [:]

    private(set) var canRollTwo = false
    private(set) var buyable: Set<Card> = []
    private(set) var swapChoices: [SwapChoice] = []

    /// A bot is choosing its move.
    private(set) var isBotThinking = false
    /// The pause before each bot move, so people can see what happens.
    @ObservationIgnored var botDelay: Duration = .milliseconds(800)

    @ObservationIgnored private var session: Core.Session?
    @ObservationIgnored private var nextLogID = 0
    @ObservationIgnored private var nextFlightID = 0
    @ObservationIgnored private var botTask: Task<Void, Never>?
    /// Grows with every new game, so a bot of an old game cannot move in a new one.
    @ObservationIgnored private var gameNumber = 0

    var active: Player? { players.indices.contains(activePlayer) ? players[activePlayer] : nil }
    var diceTotal: Int { dice.reduce(0, +) }
    /// A person may act now: it is not a bot's turn.
    var isHumanTurn: Bool { isPlaying && phase != .gameOver && active?.isBot == false }

    // ------------------------------------------------------------ setup ---

    /// A game of people only.
    func start(names: [String], seed: UInt64 = .random(in: .min ... .max)) {
        start(seats: names.map { Seat(name: $0, bot: nil) }, seed: seed)
    }

    func start(seats: [Seat], seed: UInt64 = .random(in: .min ... .max)) {
        stopBots()
        gameNumber += 1
        let count = min(max(seats.count, Self.minPlayers), Self.maxPlayers)
        session = Core.Session(Int32(count), seed)
        players = (0..<count).map { index in
            let seat = seats.indices.contains(index) ? seats[index] : Seat(name: "", bot: nil)
            let name = seat.name.trimmingCharacters(in: .whitespaces)
            return Player(id: index, name: name.isEmpty ? Self.defaultName(index) : name, bot: seat.bot)
        }
        log = []
        notice = nil
        winner = nil
        rollCount = 0
        flights = []
        landings = [:]
        refresh()
        isPlaying = true
        if let active {
            append(.turn, AppLanguage.localized( "\(active.name)'s turn"))
        }
        scheduleBotMove()
    }

    /// Back to the setup screen.
    func leave() {
        stopBots()
        gameNumber += 1
        isPlaying = false
        session = nil
    }

    static func defaultName(_ index: Int) -> String {
        AppLanguage.localized( "Player \(index + 1)")
    }

    // --------------------------------------------------------- commands ---

    func rollDice(_ count: Int) { run { $0.rollDice(Int32(count)) } }

    func keepRoll() {
        if let active, phase == .rerollDecision {
            append(.dice, AppLanguage.localized( "\(active.name) keeps the roll"))
        }
        run { $0.keepRoll() }
    }

    /// Radio Tower: throws the same number of dice again.
    func reroll() {
        let count = max(dice.count, 1)
        rerollOnly()
        if phase == .roll {
            rollDice(count)
        }
    }

    /// Radio Tower: back to the roll, where a bot picks the dice again.
    private func rerollOnly() {
        if let active, phase == .rerollDecision {
            append(.dice, AppLanguage.localized( "\(active.name) rolls again"))
        }
        run { $0.reroll() }
    }

    func buy(_ card: Card) { run { $0.buy(Int32(card.id)) } }
    func declineSwap() { run { $0.declineSwap() } }

    func pass() {
        if let active, phase == .build {
            append(.build, AppLanguage.localized( "\(active.name) builds nothing"))
        }
        run { $0.pass() }
    }

    func swap(_ choice: SwapChoice) {
        run { $0.swap(Int32(choice.opponent), Int32(choice.give.id), Int32(choice.take.id)) }
    }

    /// A person may build the card now.
    func canBuy(_ card: Card) -> Bool { isHumanTurn && buyable.contains(card) }

    /// Copies of the card the table shows: the ones in flight are not there yet.
    func shownCount(_ card: Card, of player: Player) -> Int {
        let incoming = flights.filter { $0.player == player.id && $0.card == card }.count
        return max(player.count(card) - incoming, 0)
    }

    /// The card is leaving the player's table: its place stays until it is gone.
    func isLeaving(_ card: Card, from player: Int) -> Bool {
        flights.contains { $0.from == player && $0.card == card }
    }

    /// The table has a place for the card: it has a copy, or one is leaving.
    func hasPlace(for card: Card, on player: Player) -> Bool {
        player.has(card) || isLeaving(card, from: player.id)
    }

    /// The flying card reached the table.
    func land(_ landed: Flight) {
        guard let index = flights.firstIndex(of: landed) else { return }
        flights.remove(at: index)
        landings[landed.player, default: [:]][landed.card.id, default: 0] += 1
    }

    func landingCount(_ card: Card, of player: Int) -> Int {
        landings[player]?[card.id] ?? 0
    }

    private func run(_ command: (inout Core.Session) -> Int32) {
        guard var session else { return }
        notice = nil
        let count = command(&session)
        let events = (0..<count).map { session.event($0) }
        refresh()
        events.forEach(handle)
        scheduleBotMove()
    }

    // ------------------------------------------------------------- bots ---

    /// Lets the active player's bot make one move after a pause; each move
    /// schedules the next one until a person's turn or the end of the game.
    private func scheduleBotMove() {
        botTask?.cancel()
        botTask = nil
        isBotThinking = false
        guard isPlaying, phase != .gameOver, let level = active?.bot, let session else { return }

        let game = gameNumber
        let request = BotRequest(snapshot: session.snapshot(), level: level, seed: .random(in: .min ... .max))
        let delay = botDelay
        botTask = Task { [weak self] in
            if delay > .zero {
                try? await Task.sleep(for: delay)
            }
            guard let self, !Task.isCancelled, self.gameNumber == game else { return }
            self.isBotThinking = true
            // A Hard bot plays many games in its head: off the main thread.
            let move = await Task.detached(priority: .userInitiated) { request.move() }.value
            guard !Task.isCancelled, self.gameNumber == game else { return }
            self.isBotThinking = false
            self.play(move)
        }
    }

    private func stopBots() {
        botTask?.cancel()
        botTask = nil
        isBotThinking = false
    }

    /// Waits until the bots have moved and a person may act, or the game is over.
    func waitForBots() async {
        while let task = botTask {
            await task.value
            if botTask == task { break }
        }
    }

    private func play(_ move: BotRequest.Move) {
        switch move.kind {
        case .RollDice: rollDice(move.dice)
        case .KeepRoll: keepRoll()
        case .Reroll: rerollOnly()
        case .Buy:
            if Card.all.indices.contains(move.card) {
                buy(Card.all[move.card])
            } else {
                pass()
            }
        case .Pass: pass()
        case .SwapCards: run { $0.swap(Int32(move.opponent), Int32(move.give), Int32(move.take)) }
        case .DeclineSwap: declineSwap()
        @unknown default: pass()
        }
    }

    // ----------------------------------------------------------- events ---

    private func handle(_ event: Core.Event) {
        let player = name(event.player)
        let other = name(event.otherPlayer)
        let card = Card.all.indices.contains(Int(event.card)) ? Card.all[Int(event.card)].name : ""
        let amount = Int(event.amount)

        switch event.kind {
        case .DiceRolled:
            rollCount += 1
            if event.die2 == 0 {
                append(.dice, AppLanguage.localized( "\(player) rolls \(Int(event.die1))"))
            } else {
                let total = Int(event.die1 + event.die2)
                append(.dice, AppLanguage.localized( "\(player) rolls \(Int(event.die1)) + \(Int(event.die2)) = \(total)"))
            }
        case .RerollOffered:
            append(.dice, AppLanguage.localized( "\(player) may reroll (Radio Tower)"))
        case .CoinsEarned:
            if amount > 0 {
                append(.income, AppLanguage.localized( "\(player) gets \(amount) 🪙 from \(card)"))
            }
        case .CoinsPaid:
            append(.payment, AppLanguage.localized( "\(player) pays \(other) \(amount) 🪙 for \(card)"))
        case .SwapOffered:
            append(.swap, AppLanguage.localized( "\(player) may swap establishments (Business Center)"))
        case .CardsSwapped:
            let taken = Card.all.indices.contains(Int(event.otherCard)) ? Card.all[Int(event.otherCard)].name : ""
            append(.swap, AppLanguage.localized( "\(player) gives \(card) to \(other) for \(taken)"))
            if Card.all.indices.contains(Int(event.card)), Card.all.indices.contains(Int(event.otherCard)) {
                // A person's swap dialog closes first: the cards wait for it.
                let delay = players.indices.contains(Int(event.player)) && !players[Int(event.player)].isBot ? 0.35 : 0
                addFlight(Flight(player: Int(event.otherPlayer), card: Card.all[Int(event.card)],
                                 from: Int(event.player), delay: delay))
                addFlight(Flight(player: Int(event.player), card: Card.all[Int(event.otherCard)],
                                 from: Int(event.otherPlayer), delay: delay))
            }
        case .CardBought:
            append(.build, AppLanguage.localized( "\(player) builds \(card) for \(amount) 🪙"))
            if Card.all.indices.contains(Int(event.card)) {
                addFlight(Flight(player: Int(event.player), card: Card.all[Int(event.card)]))
            }
        case .BuildStarted:
            break
        case .TurnStarted:
            if event.extraTurn {
                append(.turn, AppLanguage.localized( "\(player) takes another turn (Amusement Park)"))
            } else {
                append(.turn, AppLanguage.localized( "\(player)'s turn"))
            }
        case .GameWon:
            winner = Int(event.player)
            append(.win, AppLanguage.localized( "\(player) wins!"))
        case .Rejected:
            let text = Self.text(for: event.reason)
            notice = text
            append(.warning, text)
        @unknown default:
            break
        }
    }

    private static func text(for reason: Core.RejectReason) -> String {
        switch reason {
        case .WrongPhase: AppLanguage.localized( "This action is not available now.")
        case .GameOver: AppLanguage.localized( "The game is over.")
        case .InvalidDiceCount: AppLanguage.localized( "Roll 1 or 2 dice.")
        case .NeedsRailwayStation: AppLanguage.localized( "You need the Railway Station to roll 2 dice.")
        case .UnknownCard: AppLanguage.localized( "There is no such card.")
        case .SoldOut: AppLanguage.localized( "There are no copies of this card left.")
        case .AlreadyOwned: AppLanguage.localized( "You can own only one copy of this card.")
        case .NotEnoughCoins: AppLanguage.localized( "This card is too expensive.")
        case .InvalidSwap: AppLanguage.localized( "These cards cannot be swapped.")
        @unknown default: AppLanguage.localized( "This action is not available now.")
        }
    }

    private func name(_ player: Int32) -> String {
        players.indices.contains(Int(player)) ? players[Int(player)].name : ""
    }

    private func addFlight(_ flight: Flight) {
        var flight = flight
        flight.id = nextFlightID
        nextFlightID += 1
        flights.append(flight)
    }

    private func append(_ style: LogEntry.Style, _ text: String) {
        log.append(LogEntry(id: nextLogID, style: style, text: text))
        nextLogID += 1
    }

    // ------------------------------------------------------------ state ---

    /// Copies the core's state into the observed properties.
    private func refresh() {
        guard let session else { return }

        for index in players.indices {
            var player = players[index]
            player.coins = Int(session.coins(Int32(index)))
            player.cards = Card.all.map { Int(session.cards(Int32(index), Int32($0.id))) }
            if player != players[index] {
                players[index] = player
            }
        }
        supply = Card.all.map { Int(session.supply(Int32($0.id))) }
        activePlayer = Int(session.activePlayer())

        switch session.phase() {
        case .Roll: phase = .roll
        case .RerollDecision: phase = .rerollDecision
        case .BusinessSwap: phase = .businessSwap
        case .Build: phase = .build
        default: phase = .gameOver
        }

        let first = Int(session.die1())
        let second = Int(session.die2())
        dice = first == 0 ? [] : (second == 0 ? [first] : [first, second])
        let winnerIndex = Int(session.winner())
        winner = winnerIndex >= 0 ? winnerIndex : nil

        canRollTwo = session.canRollTwo()
        buyable = phase == .build ? Set(Card.all.filter { session.canBuy(Int32($0.id)) }) : []
        swapChoices = phase == .businessSwap ? Self.swapChoices(in: session, players: players.count) : []
    }

    private static func swapChoices(in session: Core.Session, players: Int) -> [SwapChoice] {
        let swappable = Card.all.filter(\.isSwappable)
        var choices: [SwapChoice] = []
        for opponent in 0..<players {
            for give in swappable {
                for take in swappable where session.canSwap(Int32(opponent), Int32(give.id), Int32(take.id)) {
                    choices.append(SwapChoice(opponent: opponent, give: give, take: take))
                }
            }
        }
        return choices
    }
}

/// A bot's question, to be answered on another thread: a frozen copy of the
/// game, which the C++ side never shares with the running one.
nonisolated private struct BotRequest: @unchecked Sendable {
    struct Move: @unchecked Sendable {
        let kind: Core.CommandKind
        let dice: Int
        let card: Int
        let opponent: Int
        let give: Int
        let take: Int
    }

    let snapshot: Core.Snapshot
    let level: GameModel.BotLevel
    let seed: UInt64

    nonisolated func move() -> Move {
        let coreLevel: Core.BotLevel = switch level {
        case .easy: .Easy
        case .normal: .Normal
        case .hard: .Hard
        }
        let move = snapshot.botMove(coreLevel, seed)
        return Move(kind: move.kind, dice: Int(move.dice), card: Int(move.card),
                    opponent: Int(move.opponent), give: Int(move.give), take: Int(move.take))
    }
}
