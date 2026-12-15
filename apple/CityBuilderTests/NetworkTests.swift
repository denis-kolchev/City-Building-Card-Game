import CBCGBridge
import CxxStdlib
import Foundation
import Testing
@testable import CityBuilder

/// The network game: the lines as the Qt app writes them, a whole game between
/// two models on this Mac, and, when the Qt peer runs, a game with the Qt app.
@MainActor
struct NetworkTests {
    // ---------------------------------------------------------- messages ---

    @Test func namesAreEncodedAsTheQtAppEncodesThem() {
        #expect(NetMessages.encodeName("") == "-")
        #expect(NetMessages.encodeName("Ann_1.b") == "Ann_1.b")
        #expect(NetMessages.encodeName("a-b~c d") == "a%2Db%7Ec%20d")
        #expect(NetMessages.encodeName("Анна") == "%D0%90%D0%BD%D0%BD%D0%B0")
        for name in ["", "-", "Анна Ли", "a%20b", "100%", "日本 🎲"] {
            #expect(NetMessages.decodeName(NetMessages.encodeName(name)) == name)
        }
    }

    @Test func seatsAndTheLobbySurviveTheTrip() throws {
        let seats = [
            GameModel.Seat(name: "Анна Ли", bot: nil),
            GameModel.Seat(name: "Hard Bot", bot: .hard),
            GameModel.Seat(name: "Bob", bot: nil, remote: true),
        ]
        let line = "start 2 " + NetMessages.encodeSeats(seats) + " tail"
        #expect(line == "start 2 3 p %D0%90%D0%BD%D0%BD%D0%B0%20%D0%9B%D0%B8 b2 Hard%20Bot p Bob tail")
        let words = NetMessages.words(line)
        var at = 2
        let decoded = try #require(NetMessages.decodeSeats(words, at: &at))
        #expect(words[at] == "tail")
        let mine = NetMessages.markOwnSeat(decoded, 2)
        #expect(mine.map(\.name) == ["Анна Ли", "Hard Bot", "Bob"])
        #expect(mine.map(\.remote) == [true, false, false])
        #expect(mine[1].bot == .hard)

        let lobby = [
            NetMessages.LobbySeat(name: "Ann", bot: nil),
            NetMessages.LobbySeat(name: "", bot: nil, open: true),
            NetMessages.LobbySeat(name: "Easy Bot", bot: .easy),
        ]
        #expect(NetMessages.encodeLobby(lobby) == "3 p Ann o - b0 Easy%20Bot")
        at = 0
        #expect(NetMessages.decodeLobby(NetMessages.words(NetMessages.encodeLobby(lobby)), at: &at) == lobby)

        for bad in ["", "1 p a", "6 p a p b p c p d p e p f", "2 p a", "2 p a x b", "2 p a b3 b", "+2 p a p b"] {
            var from = 0
            #expect(NetMessages.decodeSeats(NetMessages.words(bad), at: &from) == nil)
        }
    }

    @Test func commandsAndDiscoveryUseTheCoreTexts() throws {
        #expect(String(cbcg.bridge.encodeMove(.roll(2))) == "roll 2")
        #expect(String(cbcg.bridge.encodeMove(.swap(opponent: 1, give: 4, take: 12))) == "swap 1 4 12")
        var ok = false
        let move = cbcg.bridge.decodeMove(std.string("buy 6"), &ok)
        #expect(ok && move.kind == .Buy && move.card == 6)
        _ = cbcg.bridge.decodeMove(std.string("buy"), &ok)
        #expect(!ok)

        #expect(LanDiscovery.decodeQuery(LanDiscovery.query) == NetMessages.version)
        let table = try #require(LanDiscovery.decodeTable(
            LanDiscovery.encodeTable(port: 47820, open: 1, seats: 3, name: "Анна"), from: "10.0.0.7"))
        #expect(table == LanDiscovery.Table(address: "10.0.0.7", port: 47820, name: "Анна", open: 1, seats: 3, compatible: true))
        #expect(LanDiscovery.decodeTable("cbcg-table 1 47820 1 2 Bob", from: "x")?.joinable == false)
        #expect(LanDiscovery.decodeTable("cbcg-table 1 47820 3 2 Bob", from: "x") == nil)
    }

    // ------------------------------------------------------- on this Mac ---

    @Test func aWholeGameOverTheNetworkEndsTheSameAtBothMacs() async throws {
        let hostModel = GameModel()
        hostModel.botDelay = .zero
        let host = NetHost(model: hostModel)
        try await host.open(seats: [
            GameModel.Seat(name: "Ann", bot: nil),
            GameModel.Seat(name: "", bot: nil, remote: true),
            GameModel.Seat(name: "", bot: .normal),
        ], port: 0)
        #expect(!host.canStart)

        // The finder hears about the table.
        let beacon = LanBeacon(host: host, name: "Ann")
        #expect(beacon.listen(port: 0))
        let finder = LanFinder()
        finder.discoveryPort = beacon.port
        finder.targets = ["127.0.0.1"]
        finder.interval = .milliseconds(50)
        #expect(finder.start())
        try await waitFor { finder.tables.count == 1 }
        #expect(finder.tables.first?.name == "Ann")
        #expect(finder.tables.first?.port == host.port)
        #expect(finder.tables.first?.open == 1)
        finder.stop()

        let clientModel = GameModel()
        let client = NetClient(model: clientModel)
        client.join(address: "127.0.0.1", port: host.port, name: "Bob")
        try await waitFor { client.status == .waiting && client.lobby.count == 3 }
        #expect(client.seat == 1)
        #expect(client.lobby[1].name == "Bob")
        #expect(host.canStart)

        #expect(host.start())
        try await waitFor { client.status == .playing }
        #expect(clientModel.role == .client)
        #expect(clientModel.players.map(\.name) == hostModel.players.map(\.name))
        #expect(clientModel.players[1].isLocal && clientModel.players[0].isRemote)
        #expect(hostModel.players[1].isRemote)

        var random = SystemRandomNumberGenerator()
        try await playToTheEnd([hostModel, clientModel], random: &random)
        try await waitFor { clientModel.stateHash == hostModel.stateHash }
        #expect(clientModel.winner == hostModel.winner)
        #expect(client.resyncCount == 0)

        host.close()
        try await waitFor { client.status == .closed }
        #expect(clientModel.log.last?.style == .network)
    }

    @Test func aLostPlayerComesBackToTheSameSeat() async throws {
        let hostModel = GameModel()
        hostModel.botDelay = .zero
        let host = NetHost(model: hostModel)
        host.gracePeriod = .milliseconds(100)
        try await host.open(seats: [GameModel.Seat(name: "Ann", bot: nil), GameModel.Seat(name: "", bot: nil, remote: true)],
                            port: 0)
        let clientModel = GameModel()
        let client = NetClient(model: clientModel)
        client.retryInterval = .milliseconds(300)
        client.join(address: "127.0.0.1", port: host.port, name: "Bob")
        try await waitFor { client.status == .waiting }
        host.start()
        try await waitFor { client.status == .playing }

        client.dropConnection()
        // The host lets a bot play while Bob is away; Bob takes the seat back.
        try await waitFor { hostModel.players[1].isBot }
        try await waitFor { client.status == .playing && hostModel.players[1].isRemote }
        try await waitFor { clientModel.stateHash == hostModel.stateHash }
        #expect(clientModel.players[1].isLocal)
        host.close()
    }

    // ------------------------------------------------------- with Qt ---

    /// Runs when the Qt peer hosts: build/tests/cbcg_net_peer --host 47990, then
    /// TEST_RUNNER_CBCG_QT_HOST=127.0.0.1:47990 xcodebuild test ...
    @Test(.enabled(if: ProcessInfo.processInfo.environment["CBCG_QT_HOST"] != nil))
    func joinsAQtHost() async throws {
        let target = try #require(ProcessInfo.processInfo.environment["CBCG_QT_HOST"]).split(separator: ":")
        // The Qt host's table shows up in the finder.
        let finder = LanFinder()
        finder.targets = ["127.0.0.1"]
        finder.interval = .milliseconds(100)
        #expect(finder.start())
        try await waitFor { finder.tables.contains { $0.name == "Qt" && "\($0.port)" == target[1] && $0.joinable } }
        finder.stop()

        let model = GameModel()
        let client = NetClient(model: model)
        client.join(address: String(target[0]), port: UInt16(target[1]) ?? NetMessages.defaultPort, name: "Mac")
        try await waitFor(seconds: 30) { client.status == .playing }
        var random = SystemRandomNumberGenerator()
        try await playToTheEnd([model], random: &random)
        #expect(client.resyncCount == 0)
        print("Mac client: winner \(model.winner ?? -1) hash \(String(model.stateHash ?? 0, radix: 16))")
    }

    /// Runs when a Qt peer joins: build/tests/cbcg_net_peer --join-found in the
    /// background, then TEST_RUNNER_CBCG_QT_JOINS=47991 xcodebuild test ...
    @Test(.enabled(if: ProcessInfo.processInfo.environment["CBCG_QT_JOINS"] != nil))
    func hostsAQtClient() async throws {
        let port = UInt16(try #require(ProcessInfo.processInfo.environment["CBCG_QT_JOINS"])) ?? 47991
        let model = GameModel()
        model.botDelay = .zero
        let host = NetHost(model: model)
        try await host.open(seats: [GameModel.Seat(name: "Mac", bot: nil), GameModel.Seat(name: "", bot: nil, remote: true),
                                    GameModel.Seat(name: "", bot: .easy)], port: port)
        // The Qt peer finds the table.
        let beacon = LanBeacon(host: host, name: "Mac")
        #expect(beacon.listen())
        try await waitFor(seconds: 60) { host.canStart }
        #expect(host.lobby[1].name == "Qt")
        host.start()
        var random = SystemRandomNumberGenerator()
        try await playToTheEnd([model], random: &random)
        // The last turns reach the Qt client before the table closes.
        try await Task.sleep(for: .seconds(2))
        print("Mac host: winner \(model.winner ?? -1) hash \(String(model.stateHash ?? 0, radix: 16))")
        host.close()
    }

    // ----------------------------------------------------------- helpers ---

    /// Plays random moves for the people at the models until the game is over
    /// at every one of them.
    private func playToTheEnd(_ models: [GameModel], random: inout SystemRandomNumberGenerator) async throws {
        let deadline = ContinuousClock.now + .seconds(120)
        while models.contains(where: { $0.phase != .gameOver }) {
            #expect(ContinuousClock.now < deadline, "the game does not end")
            guard ContinuousClock.now < deadline else { return }
            for model in models {
                model.flights.forEach(model.land)
                guard model.isHumanTurn else { continue }
                let before = model.stateHash
                let notices = model.log.count
                act(model, random: &random)
                // A client's command comes back as the host's turn.
                try await waitFor { model.stateHash != before || model.log.count != notices || !model.isHumanTurn }
            }
            try await Task.sleep(for: .milliseconds(2))
        }
    }

    private func act(_ model: GameModel, random: inout SystemRandomNumberGenerator) {
        switch model.phase {
        case .roll:
            model.rollDice(model.canRollTwo && Bool.random(using: &random) ? 2 : 1)
        case .rerollDecision:
            if Bool.random(using: &random) { model.keepRoll() } else { model.reroll() }
        case .businessSwap:
            if let choice = model.swapChoices.randomElement(using: &random), Bool.random(using: &random) {
                model.swap(choice)
            } else {
                model.declineSwap()
            }
        case .build:
            if let card = model.buyable.randomElement(using: &random), Int.random(in: 0..<4, using: &random) > 0 {
                model.buy(card)
            } else {
                model.pass()
            }
        case .gameOver:
            break
        }
    }

    private func waitFor(seconds: Double = 10, line: Int = #line, _ done: () -> Bool) async throws {
        let deadline = ContinuousClock.now + .seconds(seconds)
        while !done() {
            guard ContinuousClock.now < deadline else {
                Issue.record("timed out waiting at line \(line)")
                throw CancellationError()
            }
            try await Task.sleep(for: .milliseconds(5))
        }
    }
}
