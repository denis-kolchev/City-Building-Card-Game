import CBCGBridge
import Foundation

/// A player at another computer than the host. It joins the host's table,
/// shows the lobby, and during the game keeps its GameModel in step with the
/// host: the host's turns are replayed, the player's commands go to the host.
/// A lost connection is tried again for a while with the same seat.
/// NetworkClient of the Qt app does the same.
@Observable
final class NetClient {
    enum Status: Equatable {
        case idle
        case connecting
        /// Seated; the host has not started the game.
        case waiting
        case playing
        /// Lost the connection during the game.
        case reconnecting
        /// See `message`.
        case closed
    }

    private(set) var status: Status = .idle
    /// Why the connection closed, or what is going on.
    private(set) var message = ""
    /// This Mac's seat; -1 before the host gives one.
    private(set) var seat = -1
    private(set) var lobby: [NetMessages.LobbySeat] = []
    /// Turns that did not fit and needed the host's state; for tests.
    private(set) var resyncCount = 0

    /// How often and how many times to try again after a lost connection.
    @ObservationIgnored var retryInterval: Duration = .seconds(2)
    @ObservationIgnored var retryAttempts = 15

    @ObservationIgnored private let model: GameModel
    @ObservationIgnored private var connection: LineConnection?
    @ObservationIgnored private var retryTask: Task<Void, Never>?
    @ObservationIgnored private var address = ""
    @ObservationIgnored private var port: UInt16 = 0
    @ObservationIgnored private var name = ""
    @ObservationIgnored private var token = ""
    @ObservationIgnored private var syncing = false
    @ObservationIgnored private var attemptsLeft = 0

    init(model: GameModel) {
        self.model = model
        model.onCommand = { [weak self] command in
            guard let self, self.status == .playing, !self.syncing else { return }
            self.send("cmd " + command)
        }
        model.onDesync = { [weak self] in
            guard let self, !self.syncing else { return }
            self.syncing = true
            self.resyncCount += 1
            self.send("sync")
        }
    }

    isolated deinit {
        leave()
    }

    func join(address: String, port: UInt16, name: String) {
        leave()
        self.address = address.trimmingCharacters(in: .whitespaces)
        self.port = port
        self.name = name.trimmingCharacters(in: .whitespaces)
        token = ""
        seat = -1
        lobby = []
        setStatus(.connecting, AppLanguage.localized("Connecting to \(self.address)…"))
        connectNow()
    }

    /// Tells the host and closes the connection.
    func leave() {
        retryTask?.cancel()
        retryTask = nil
        connection?.send("bye")
        closeConnection()
        if status != .idle && status != .closed {
            setStatus(.idle)
        }
    }

    /// Breaks the connection as a failing network would; for tests.
    func dropConnection() {
        connection?.abort()
    }

    private func closeConnection() {
        guard let connection else { return }
        connection.onLine = nil
        connection.onClose = nil
        connection.onFailed = nil
        connection.onReady = nil
        connection.close()
        self.connection = nil
    }

    private func connectNow() {
        closeConnection()
        let connection = LineConnection(host: address, port: port)
        self.connection = connection
        connection.onReady = { [weak self, weak connection] in
            guard let self, let connection, connection === self.connection else { return }
            self.send("hello \(NetMessages.version) \(self.token.isEmpty ? "-" : self.token) \(NetMessages.encodeName(self.name))")
        }
        connection.onFailed = { [weak self, weak connection] error in
            guard let self, let connection, connection === self.connection else { return }
            self.connection = nil
            if self.status == .reconnecting {
                self.scheduleRetry()
            } else {
                self.setStatus(.closed, AppLanguage.localized("Could not connect to \(self.address): \(error)"))
            }
        }
        connection.onClose = { [weak self, weak connection] in
            guard let self, let connection, connection === self.connection else { return }
            self.lost()
        }
        connection.onLine = { [weak self, weak connection] line in
            guard let self, let connection, connection === self.connection else { return }
            self.receive(line)
        }
        connection.start()
    }

    private func lost() {
        connection = nil
        switch status {
        case .playing where model.isPlaying:
            attemptsLeft = retryAttempts
            model.note(AppLanguage.localized("Lost the connection to the host. Reconnecting…"))
            setStatus(.reconnecting, AppLanguage.localized("Reconnecting to \(address)…"))
            scheduleRetry()
        case .reconnecting:
            scheduleRetry()
        case .closed:
            break
        default:
            setStatus(.closed, AppLanguage.localized("Lost the connection to the host."))
        }
    }

    private func scheduleRetry() {
        retryTask?.cancel()
        let interval = retryInterval
        retryTask = Task { [weak self] in
            try? await Task.sleep(for: interval)
            guard !Task.isCancelled else { return }
            self?.retry()
        }
    }

    private func retry() {
        guard status == .reconnecting else { return }
        guard attemptsLeft > 0 else {
            model.note(AppLanguage.localized("Could not reconnect to the host."))
            setStatus(.closed, AppLanguage.localized("Could not reconnect to the host."))
            return
        }
        attemptsLeft -= 1
        connectNow()
    }

    private func send(_ line: String) {
        connection?.send(line)
    }

    private func setStatus(_ status: Status, _ message: String = "") {
        self.status = status
        self.message = message
    }

    private func playerName(_ index: Int) -> String {
        model.players.indices.contains(index) ? model.players[index].name : GameModel.defaultName(index)
    }

    // ---------------------------------------------------------- receive ---

    private func receive(_ line: String) {
        let words = NetMessages.words(line)
        guard let kind = words.first else { return }
        func seatAt(_ at: Int) -> Int? {
            guard at < words.count, model.isPlaying else { return nil }
            return NetMessages.decodeNumber(words[at], 0, model.players.count - 1)
        }

        switch kind {
        case "welcome" where words.count == 3:
            seat = NetMessages.decodeNumber(words[1], 0, NetMessages.maxPlayers - 1) ?? -1
            token = String(words[2])
            if status == .connecting {
                setStatus(.waiting, AppLanguage.localized("Waiting for the host to start the game…"))
            }
        case "refused":
            let reason = words.count > 1 ? words[1] : ""
            let text = switch reason {
            case "version": AppLanguage.localized("The host plays another version of the game.")
            case "full": AppLanguage.localized("There is no free seat at this table.")
            case "started": AppLanguage.localized("The game has already started.")
            default: AppLanguage.localized("The host refused to seat you.")
            }
            closeConnection()
            if status == .reconnecting {
                model.note(text)
            }
            setStatus(.closed, text)
        case "lobby":
            var at = 1
            if let lobby = NetMessages.decodeLobby(words, at: &at) {
                self.lobby = lobby
            }
        case "start" where words.count > 2, "state" where words.count > 2:
            guard let seat = NetMessages.decodeNumber(words[1], 0, NetMessages.maxPlayers - 1) else { return }
            var at = 2
            guard let seats = NetMessages.decodeSeats(words, at: &at) else { return }
            let state = NetMessages.rest(words, from: at)
            let mine = NetMessages.markOwnSeat(seats, seat)
            self.seat = seat
            let returning = status == .reconnecting
            if kind == "start" {
                guard model.join(state: state, seats: mine) else { return }
            } else {
                model.resync(state: state, seats: mine)
            }
            syncing = false
            setStatus(.playing)
            if returning {
                model.note(AppLanguage.localized("Reconnected to the host."))
            }
        case "turn":
            guard !syncing, status == .playing else { return }
            // A turn that does not fit asks for the state through onDesync.
            model.playTurn(NetMessages.rest(words, from: 1))
        case "rejected" where words.count == 2:
            if let value = NetMessages.decodeNumber(words[1], 0, 255), let reason = NetMessages.rejectReason(value) {
                model.showRejection(reason)
            }
        case "away":
            if let seat = seatAt(1) {
                model.note(AppLanguage.localized("\(playerName(seat)) lost the connection"))
            }
        case "bot":
            if let seat = seatAt(1), words.count > 2, let level = NetMessages.decodeBot(words[2]) {
                model.setSeat(seat, GameModel.Seat(name: "", bot: level, remote: false))
                model.note(AppLanguage.localized("\(level.name) plays for \(playerName(seat))"))
            }
        case "back":
            if let seat = seatAt(1) {
                model.setSeat(seat, GameModel.Seat(name: "", bot: nil, remote: seat != self.seat))
                model.note(AppLanguage.localized("\(playerName(seat)) is back"))
            }
        case "bye":
            closeConnection()
            retryTask?.cancel()
            if model.isPlaying {
                model.note(AppLanguage.localized("The host closed the table."))
            }
            setStatus(.closed, AppLanguage.localized("The host closed the table."))
        default:
            break
        }
    }
}
