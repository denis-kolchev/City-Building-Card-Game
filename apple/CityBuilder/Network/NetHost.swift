import Foundation
import Network

/// The host of a network game. It opens the table on a port, seats the people
/// who join, starts the game in its GameModel and keeps every client in step:
/// their commands go to GameModel.playRemote, and every turn the model plays
/// goes out to all of them. NetworkHost of the Qt app does the same.
///
/// A person who loses the connection keeps the seat: after a grace period a
/// Normal bot plays for them, and they take the seat back when they return.
@Observable
final class NetHost {
    /// The bot that plays for a person who is away.
    static let standIn = GameModel.BotLevel.normal

    private struct Place {
        /// As chosen at the setup.
        var seat: GameModel.Seat
        var connection: LineConnection?
        var token = ""
        /// Lost the connection during the game.
        var away = false
        /// A bot plays for the person who is away.
        var botPlays = false
        var grace: Task<Void, Never>?
    }

    private var places: [Place] = []
    private(set) var isOpen = false
    private(set) var isStarted = false
    private(set) var port: UInt16 = 0

    /// How long a lost person's seat waits before a bot plays for them.
    @ObservationIgnored var gracePeriod: Duration = .seconds(20)

    @ObservationIgnored private let model: GameModel
    @ObservationIgnored private var listener: NWListener?
    /// Connections that have not said hello yet.
    @ObservationIgnored private var newcomers: [LineConnection] = []

    init(model: GameModel) {
        self.model = model
        model.onTurn = { [weak self] turn in
            guard let self, self.isStarted else { return }
            self.sendAll("turn " + turn)
        }
        // The first game and every game played again.
        model.onGameStarted = { [weak self] in
            guard let self, self.isStarted, self.model.role == .host else { return }
            for index in self.places.indices {
                self.sendGame(index, "start")
            }
        }
    }

    isolated deinit {
        close()
    }

    /// Opens the table: the remote seats wait for people at other computers,
    /// the others are this Mac's people and bots. Port 0 takes any free port.
    func open(seats: [GameModel.Seat], port: UInt16 = NetMessages.defaultPort) async throws {
        close()
        guard (GameModel.minPlayers...GameModel.maxPlayers).contains(seats.count) else {
            throw NetError(AppLanguage.localized("A game needs \(GameModel.minPlayers) to \(GameModel.maxPlayers) players."))
        }
        let listener = try NWListener(using: LineConnection.parameters(),
                                      on: port == 0 ? .any : NWEndpoint.Port(rawValue: port) ?? .any)
        listener.newConnectionHandler = { [weak self] connection in
            MainActor.assumeIsolated { self?.accept(connection) }
        }
        self.listener = listener
        let started = Flag()
        do {
            try await withCheckedThrowingContinuation { (continuation: CheckedContinuation<Void, Error>) in
                listener.stateUpdateHandler = { [weak self] state in
                    MainActor.assumeIsolated {
                        switch state {
                        case .ready:
                            if !started.on {
                                started.on = true
                                continuation.resume()
                            }
                        case .failed(let error), .waiting(let error):
                            if !started.on {
                                started.on = true
                                continuation.resume(throwing: NetError(error.localizedDescription))
                            } else {
                                self?.close()
                            }
                        case .cancelled:
                            if !started.on {
                                started.on = true
                                continuation.resume(throwing: CancellationError())
                            }
                        default:
                            break
                        }
                    }
                }
                listener.start(queue: .main)
            }
        } catch {
            listener.cancel()
            self.listener = nil
            throw error
        }

        self.port = listener.port?.rawValue ?? port
        places = seats.map { seat in
            var place = Place(seat: seat)
            if seat.remote {
                place.seat.bot = nil
                place.seat.name = ""
            }
            return place
        }
        isStarted = false
        isOpen = true
    }

    /// Tells the clients and closes the table.
    func close() {
        for index in places.indices {
            if let connection = places[index].connection {
                connection.send("bye")
                connection.close()
            }
            places[index].connection = nil
            places[index].grace?.cancel()
        }
        newcomers.forEach { $0.close() }
        newcomers = []
        places = []
        listener?.stateUpdateHandler = nil
        listener?.newConnectionHandler = nil
        listener?.cancel()
        listener = nil
        isStarted = false
        isOpen = false
    }

    var lobby: [NetMessages.LobbySeat] {
        places.indices.map { index in
            let place = places[index]
            let open = place.seat.remote && place.connection == nil
            return NetMessages.LobbySeat(name: open ? "" : nameOf(index), bot: place.seat.bot, open: open)
        }
    }

    /// Every remote seat is taken.
    var canStart: Bool {
        isOpen && !places.isEmpty && places.allSatisfy { !$0.seat.remote || $0.connection != nil }
    }

    /// Starts the game in the model; false while a seat is open.
    @discardableResult
    func start() -> Bool {
        guard canStart else { return false }
        isStarted = true
        model.host(seats: sessionSeats())
        return true
    }

    /// The addresses at which the others can reach this Mac.
    static func localAddresses() -> [String] {
        var addresses: [String] = []
        var list: UnsafeMutablePointer<ifaddrs>?
        guard getifaddrs(&list) == 0, let first = list else { return [] }
        defer { freeifaddrs(list) }
        for pointer in sequence(first: first, next: { $0.pointee.ifa_next }) {
            let entry = pointer.pointee
            guard let address = entry.ifa_addr, address.pointee.sa_family == UInt8(AF_INET),
                  entry.ifa_flags & UInt32(IFF_UP) != 0, entry.ifa_flags & UInt32(IFF_LOOPBACK) == 0 else { continue }
            let ipv4 = address.withMemoryRebound(to: sockaddr_in.self, capacity: 1) { $0.pointee.sin_addr }
            let text = Self.text(of: ipv4)
            // Link-local addresses are no use to anyone else.
            if !text.hasPrefix("169.254."), !addresses.contains(text) {
                addresses.append(text)
            }
        }
        return addresses
    }

    static func text(of address: in_addr) -> String {
        var address = address
        var buffer = [CChar](repeating: 0, count: Int(INET_ADDRSTRLEN))
        inet_ntop(AF_INET, &address, &buffer, socklen_t(INET_ADDRSTRLEN))
        return String(decoding: buffer.prefix { $0 != 0 }.map { UInt8(bitPattern: $0) }, as: UTF8.self)
    }

    // ------------------------------------------------------------ seats ---

    private func sessionSeats() -> [GameModel.Seat] {
        places.indices.map { index in
            var seat = places[index].seat
            seat.name = nameOf(index)
            if places[index].botPlays {
                seat.bot = Self.standIn
                seat.remote = false
            }
            return seat
        }
    }

    private func nameOf(_ index: Int) -> String {
        let seat = places[index].seat
        let name = seat.name.trimmingCharacters(in: .whitespaces)
        if !name.isEmpty {
            return name
        }
        return seat.bot?.name ?? GameModel.defaultName(index)
    }

    private func placeOf(_ connection: LineConnection) -> Int? {
        places.firstIndex { $0.connection === connection }
    }

    // --------------------------------------------------------- arrivals ---

    private func accept(_ nwConnection: NWConnection) {
        let connection = LineConnection(nwConnection)
        newcomers.append(connection)
        connection.onLine = { [weak self, weak connection] line in
            guard let self, let connection else { return }
            self.receive(connection, line)
        }
        let gone: () -> Void = { [weak self, weak connection] in
            guard let self, let connection else { return }
            self.lost(connection, leaving: false)
        }
        connection.onClose = gone
        connection.onFailed = { _ in gone() }
        connection.start()
    }

    private func receive(_ connection: LineConnection, _ line: String) {
        let words = NetMessages.words(line)
        guard let kind = words.first else { return }

        if newcomers.contains(where: { $0 === connection }) {
            if kind == "hello" {
                hello(connection, words)
            }
            return
        }
        guard let index = placeOf(connection) else { return }
        switch kind {
        case "cmd":
            guard isStarted else { return }
            if let reason = model.playRemote(player: index, command: NetMessages.rest(words, from: 1)) {
                connection.send("rejected \(reason.rawValue)")
            }
        case "sync":
            if isStarted {
                sendGame(index, "state")
            }
        case "bye":
            lost(connection, leaving: true)
        default:
            break
        }
    }

    private func hello(_ connection: LineConnection, _ words: [Substring]) {
        func refuse(_ reason: String) {
            connection.send("refused " + reason)
            newcomers.removeAll { $0 === connection }
            connection.close()
        }

        guard words.count == 4, NetMessages.decodeNumber(words[1], 0, 1 << 30) == NetMessages.version else {
            refuse("version")
            return
        }
        let token = String(words[2])
        let name = NetMessages.decodeName(words[3]).trimmingCharacters(in: .whitespaces)

        // A player coming back takes their own seat.
        if token != "-", let index = places.firstIndex(where: { $0.seat.remote && $0.token == token }) {
            if let old = places[index].connection {
                // The old connection has not noticed yet that it is gone.
                places[index].connection = nil
                old.onClose = nil
                old.onLine = nil
                old.close()
            }
            seat(index, connection, name: places[index].seat.name)
            return
        }
        if isStarted {
            refuse("started")
            return
        }
        if let index = places.firstIndex(where: { $0.seat.remote && $0.connection == nil }) {
            seat(index, connection, name: name)
            return
        }
        refuse("full")
    }

    private func seat(_ index: Int, _ connection: LineConnection, name: String) {
        newcomers.removeAll { $0 === connection }
        places[index].connection = connection
        if places[index].token.isEmpty {
            places[index].token = Self.newToken()
        }
        places[index].seat.name = name.isEmpty ? GameModel.defaultName(index) : name
        connection.send("welcome \(index) \(places[index].token)")

        guard isStarted else {
            sendLobby()
            return
        }

        // Back in the game.
        places[index].grace?.cancel()
        places[index].grace = nil
        let wasAway = places[index].away || places[index].botPlays
        places[index].away = false
        if places[index].botPlays {
            places[index].botPlays = false
            model.setSeat(index, GameModel.Seat(name: places[index].seat.name, bot: nil, remote: true))
        }
        sendGame(index, "state")
        if wasAway {
            model.note(AppLanguage.localized("\(places[index].seat.name) is back"))
            sendAll("back \(index)", except: index)
        }
    }

    private static func newToken() -> String {
        (0..<4).map { _ in String(format: "%08x", UInt32.random(in: .min ... .max)) }.joined()
    }

    // ------------------------------------------------------- departures ---

    private func lost(_ connection: LineConnection, leaving: Bool) {
        if newcomers.contains(where: { $0 === connection }) {
            newcomers.removeAll { $0 === connection }
            return
        }
        guard let index = placeOf(connection) else { return }
        places[index].connection = nil
        connection.onClose = nil
        connection.onLine = nil
        connection.close()

        guard isStarted else {
            // The seat is open again.
            places[index].token = ""
            places[index].seat.name = ""
            sendLobby()
            return
        }

        places[index].away = true
        let name = places[index].seat.name
        model.note(leaving ? AppLanguage.localized("\(name) left the game")
                           : AppLanguage.localized("\(name) lost the connection"))
        sendAll("away \(index)")
        if leaving {
            letBotPlay(index)
            return
        }
        places[index].grace?.cancel()
        let grace = gracePeriod
        places[index].grace = Task { [weak self] in
            try? await Task.sleep(for: grace)
            guard !Task.isCancelled else { return }
            self?.letBotPlay(index)
        }
    }

    private func letBotPlay(_ index: Int) {
        guard places.indices.contains(index), places[index].connection == nil, !places[index].botPlays else { return }
        places[index].botPlays = true
        places[index].grace?.cancel()
        places[index].grace = nil
        let name = places[index].seat.name
        model.setSeat(index, GameModel.Seat(name: name, bot: Self.standIn, remote: false))
        model.note(AppLanguage.localized("\(Self.standIn.name) plays for \(name)"))
        sendAll("bot \(index) \(NetMessages.botWord(Self.standIn))")
    }

    // ---------------------------------------------------------- sending ---

    private func sendLobby() {
        sendAll("lobby " + NetMessages.encodeLobby(lobby))
    }

    private func sendGame(_ index: Int, _ kind: String) {
        guard let connection = places[index].connection, model.isPlaying, let state = model.stateText else { return }
        let seats = NetMessages.encodeSeats(model.players.map(\.seat))
        connection.send("\(kind) \(index) \(seats) \(state)")
    }

    private func sendAll(_ line: String, except: Int = -1) {
        for index in places.indices where index != except {
            places[index].connection?.send(line)
        }
    }
}

/// A network error with a text for the player.
nonisolated struct NetError: LocalizedError {
    let message: String
    init(_ message: String) { self.message = message }
    var errorDescription: String? { message }
}

/// Set once, read on the main actor.
private final class Flag {
    var on = false
}
