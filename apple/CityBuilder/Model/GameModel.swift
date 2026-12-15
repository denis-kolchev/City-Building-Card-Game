import CBCGBridge
import CxxStdlib
import Foundation
import Observation

/// One game on one Mac: sends the players' commands to the core and keeps the
/// state the views show, updated after the events of each command. Computer
/// players move by themselves, a step at a time, so people can follow them.
///
/// A game over the network has a host and clients (see `role`). The host
/// keeps the game: the commands of people at other computers come in through
/// `playRemote`, and every command it accepts goes out through `onTurn`. A
/// client only replays the host's turns (`playTurn`); the commands of its own
/// player go out through `onCommand`. The bots play at the host. The same model
/// as GameSession of the Qt app, so the two play together.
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
        /// A person at another computer.
        var remote = false
    }

    /// Where the game is kept.
    enum Role: Equatable {
        /// Here, with everyone at this Mac.
        case offline
        /// Here; people at other computers send their commands.
        case host
        /// At the host; this Mac replays the host's turns.
        case client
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
        var name: String
        /// nil for a person.
        var bot: BotLevel?
        /// A person at another computer.
        var remote = false
        var coins = 0
        /// Copies of each card, by card id.
        var cards: [Int] = Array(repeating: 0, count: Card.all.count)

        func count(_ card: Card) -> Int { cards[card.id] }
        func has(_ card: Card) -> Bool { count(card) > 0 }
        var landmarksBuilt: Int { Card.landmarks.filter(has).count }
        var isBot: Bool { bot != nil }
        /// A person at another computer.
        var isRemote: Bool { remote && bot == nil }
        /// A person at this Mac.
        var isLocal: Bool { bot == nil && !remote }
        var seat: Seat { Seat(name: name, bot: bot, remote: remote) }
    }

    struct LogEntry: Identifiable, Equatable {
        enum Style { case turn, dice, income, payment, build, swap, win, warning, network }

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
    private(set) var role: Role = .offline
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

    /// Host: a command was accepted; every client must replay this turn.
    @ObservationIgnored var onTurn: ((String) -> Void)?
    /// Host: a new game started, also after Play Again; the clients need it.
    @ObservationIgnored var onGameStarted: (() -> Void)?
    /// Client: this Mac's player chose a command for the host.
    @ObservationIgnored var onCommand: ((String) -> Void)?
    /// Client: a turn of the host did not fit this game; ask for the state.
    @ObservationIgnored var onDesync: (() -> Void)?
    /// The game was left: the network goes too.
    @ObservationIgnored var onLeave: (() -> Void)?

    @ObservationIgnored private var session: Core.Session?
    @ObservationIgnored private var nextLogID = 0
    @ObservationIgnored private var nextFlightID = 0
    @ObservationIgnored private var botTask: Task<Void, Never>?
    /// Grows with every new game, so a bot of an old game cannot move in a new one.
    @ObservationIgnored private var gameNumber = 0

    var active: Player? { players.indices.contains(activePlayer) ? players[activePlayer] : nil }
    var diceTotal: Int { dice.reduce(0, +) }
    /// A person at this Mac may act now: not a bot, not a person elsewhere.
    var isHumanTurn: Bool { isPlaying && phase != .gameOver && active?.isLocal == true }
    var isNetworkGame: Bool { role != .offline }
    /// The whole state as the protocol writes it, for the clients.
    var stateText: String? { session.map { String($0.state()) } }
    /// Equal at every computer that keeps up with the host.
    var stateHash: UInt64? { session?.stateHash() }

    // ------------------------------------------------------------ setup ---

    /// A game of people only.
    func start(names: [String], seed: UInt64 = .random(in: .min ... .max)) {
        start(seats: names.map { Seat(name: $0, bot: nil) }, seed: seed)
    }

    func start(seats: [Seat], seed: UInt64 = .random(in: .min ... .max)) {
        let count = min(max(seats.count, Self.minPlayers), Self.maxPlayers)
        begin(.offline, Core.Session(Int32(count), seed), seats: seats.map { Seat(name: $0.name, bot: $0.bot) })
    }

    /// The host's game: as start(), and every accepted command goes out through onTurn.
    func host(seats: [Seat], seed: UInt64 = .random(in: .min ... .max)) {
        let count = min(max(seats.count, Self.minPlayers), Self.maxPlayers)
        begin(.host, Core.Session(Int32(count), seed), seats: seats)
        onGameStarted?()
    }

    /// A game the host keeps, from the host's state; this Mac's player is the
    /// one seat that is neither remote nor a bot. False for a bad state.
    @discardableResult
    func join(state: String, seats: [Seat]) -> Bool {
        var session = Core.Session(Int32(max(seats.count, Self.minPlayers)), 0)
        guard session.followHost(std.string(state)), Int(session.playerCount()) == seats.count else { return false }
        begin(.client, session, seats: seats)
        return true
    }

    /// A new game with the same seats; a client waits for the host instead.
    func restart() {
        let seats = players.map(\.seat)
        switch role {
        case .offline: start(seats: seats)
        case .host: host(seats: seats)
        case .client: break
        }
    }

    private func begin(_ role: Role, _ session: Core.Session, seats: [Seat]) {
        stopBots()
        gameNumber += 1
        self.role = role
        self.session = session
        let count = Int(session.playerCount())
        players = (0..<count).map { index in
            let seat = seats.indices.contains(index) ? seats[index] : Seat(name: "", bot: nil)
            let name = seat.name.trimmingCharacters(in: .whitespaces)
            return Player(id: index, name: name.isEmpty ? Self.defaultName(index) : name, bot: seat.bot,
                          remote: seat.remote && seat.bot == nil)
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
        role = .offline
        let leaving = onLeave
        onLeave = nil
        leaving?()
    }

    static func defaultName(_ index: Int) -> String {
        AppLanguage.localized( "Player \(index + 1)")
    }

    // --------------------------------------------------------- commands ---

    func rollDice(_ count: Int) { run(.roll(count)) }
    func keepRoll() { run(.keep) }

    /// Radio Tower: throws the same number of dice again.
    func reroll() {
        let count = max(dice.count, 1)
        guard phase == .rerollDecision else { return }
        if role == .client {
            // The host plays both; this game changes only when its turns come back.
            run(.reroll)
            run(.roll(count))
            return
        }
        run(.reroll)
        if phase == .roll {
            rollDice(count)
        }
    }

    func buy(_ card: Card) { run(.buy(card.id)) }
    func declineSwap() { run(.declineSwap) }
    func pass() { run(.pass) }

    func swap(_ choice: SwapChoice) {
        run(.swap(opponent: choice.opponent, give: choice.give.id, take: choice.take.id))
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

    /// What a person at this Mac asked for: played here, or sent to the host.
    private func run(_ move: Core.BotMove) {
        guard session != nil, isHumanTurn else { return }
        if role == .client {
            onCommand?(String(Core.encodeMove(move)))
            return
        }
        play(move)
    }

    /// Applies the command here; the host also sends it out.
    private func play(_ move: Core.BotMove) {
        guard var session else { return }
        notice = nil
        describe(move)
        let count = session.play(move)
        let events = (0..<count).map { session.event($0) }
        if role == .host, case let turn = String(session.lastTurn()), !turn.isEmpty {
            // Before anything reacts to the change, so the turns go out in order.
            onTurn?(turn)
        }
        show(events)
    }

    /// Shows what the events changed.
    private func show(_ events: [Core.Event]) {
        refresh()
        events.forEach(handle)
        scheduleBotMove()
    }

    /// The log line some commands bring, before they are played.
    private func describe(_ move: Core.BotMove) {
        guard let active else { return }
        switch move.kind {
        case .KeepRoll where phase == .rerollDecision:
            append(.dice, AppLanguage.localized( "\(active.name) keeps the roll"))
        case .Reroll where phase == .rerollDecision:
            append(.dice, AppLanguage.localized( "\(active.name) rolls again"))
        case .Pass where phase == .build:
            append(.build, AppLanguage.localized( "\(active.name) builds nothing"))
        default:
            break
        }
    }

    // ---------------------------------------------------------- network ---

    /// Host: a command of the person at another computer in the seat. Returns
    /// why it is refused; a refused command changes nothing here.
    func playRemote(player: Int, command: String) -> Core.RejectReason? {
        guard role == .host, let session else { return .WrongPhase }
        guard phase != .gameOver else { return .GameOver }
        guard player == activePlayer, players.indices.contains(player), players[player].isRemote else { return .WrongPhase }
        var ok = false
        let move = Core.decodeMove(std.string(command), &ok)
        guard ok else { return .WrongPhase }
        // Tried on a copy first: a refused command must not reach this table's log.
        var trial = session.clone()
        let count = trial.play(move)
        if count == 1, case let event = trial.event(0), event.kind == .Rejected {
            return event.reason
        }
        play(move)
        return nil
    }

    /// Client: a turn of the host. False when it does not fit this game:
    /// onDesync asks for the host's state.
    @discardableResult
    func playTurn(_ turn: String) -> Bool {
        guard role == .client, var session else { return false }
        notice = nil
        var ok = false
        var player: Int32 = -1
        let move = Core.decodeTurnMove(std.string(turn), &player, &ok)
        if ok {
            describe(move)
        }
        let count = session.replay(std.string(turn))
        guard count >= 0 else {
            onDesync?()
            return false
        }
        show((0..<count).map { session.event($0) })
        return true
    }

    /// Client: the host's state, after a lost connection or a lost track.
    func resync(state: String, seats: [Seat]) {
        guard role == .client, var session, Int(session.playerCount()) == seats.count else {
            join(state: state, seats: seats)
            return
        }
        guard session.followHost(std.string(state)) else { return }
        for (index, seat) in seats.enumerated() where players.indices.contains(index) {
            setSeat(index, seat)
        }
        flights = []
        notice = nil
        refresh()
        scheduleBotMove()
    }

    /// Client: the host refused a command of this Mac's player.
    func showRejection(_ reason: Core.RejectReason) {
        guard isPlaying else { return }
        let text = Self.text(for: reason)
        notice = text
        append(.warning, text)
    }

    /// Who plays for the seat from now on: a bot for a person who lost the
    /// connection, and the person again on return.
    func setSeat(_ player: Int, _ seat: Seat) {
        guard players.indices.contains(player) else { return }
        let name = seat.name.trimmingCharacters(in: .whitespaces)
        if !name.isEmpty {
            players[player].name = name
        }
        players[player].bot = seat.bot
        players[player].remote = seat.remote && seat.bot == nil
        if isPlaying {
            scheduleBotMove()
        }
    }

    /// A line about the connection in the log.
    func note(_ text: String) {
        guard isPlaying else { return }
        append(.network, text)
    }

    // ------------------------------------------------------------- bots ---

    /// Lets the active player's bot make one move after a pause; each move
    /// schedules the next one until a person's turn or the end of the game.
    private func scheduleBotMove() {
        botTask?.cancel()
        botTask = nil
        isBotThinking = false
        // A client's bots play at the host.
        guard isPlaying, role != .client, phase != .gameOver, let level = active?.bot, let session else { return }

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
            self.playBot(move.core)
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

    /// A bot's move; Reroll only goes back to the roll, where the bot picks the dice again.
    private func playBot(_ move: Core.BotMove) {
        guard active?.isBot == true else { return }
        play(move)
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

        var core: Core.BotMove {
            var move = Core.BotMove()
            move.kind = kind
            move.dice = Int32(dice)
            move.card = Int32(card)
            move.opponent = Int32(opponent)
            move.give = Int32(give)
            move.take = Int32(take)
            return move
        }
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

/// The commands, as the bridge takes them.
extension Core.BotMove {
    private static func make(_ kind: Core.CommandKind, _ fill: (inout Core.BotMove) -> Void = { _ in }) -> Core.BotMove {
        var move = Core.BotMove()
        move.kind = kind
        fill(&move)
        return move
    }

    static func roll(_ count: Int) -> Core.BotMove { make(.RollDice) { $0.dice = Int32(count) } }
    static var keep: Core.BotMove { make(.KeepRoll) }
    static var reroll: Core.BotMove { make(.Reroll) }
    static func buy(_ card: Int) -> Core.BotMove { make(.Buy) { $0.card = Int32(card) } }
    static var pass: Core.BotMove { make(.Pass) }
    static var declineSwap: Core.BotMove { make(.DeclineSwap) }

    static func swap(opponent: Int, give: Int, take: Int) -> Core.BotMove {
        make(.SwapCards) {
            $0.opponent = Int32(opponent)
            $0.give = Int32(give)
            $0.take = Int32(take)
        }
    }
}
