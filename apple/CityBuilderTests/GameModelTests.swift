import Testing
@testable import CityBuilder

@MainActor
struct GameModelTests {
    @Test func startsWithThreeCoinsAndTwoCards() {
        let model = GameModel()
        model.start(names: ["Anna", "", "Boris"], seed: 1)

        #expect(model.isPlaying)
        #expect(model.players.map(\.name) == ["Anna", GameModel.defaultName(1), "Boris"])
        #expect(model.players.allSatisfy { $0.coins == 3 })
        #expect(model.phase == .roll)
        #expect(model.activePlayer == 0)
        #expect(!model.canRollTwo)

        let wheat = Card.all.first { $0.key == "WheatField" }!
        let bakery = Card.all.first { $0.key == "Bakery" }!
        #expect(model.players.allSatisfy { $0.count(wheat) == 1 && $0.count(bakery) == 1 })
    }

    @Test func cardsComeFromTheCore() {
        #expect(Card.all.count == 19)
        #expect(Card.landmarks.map(\.key) == ["RailwayStation", "ShoppingMall", "AmusementPark", "RadioTower"])
        let restaurant = Card.all.first { $0.key == "Restaurant" }!
        #expect(restaurant.rollText == "9–10")
        #expect(restaurant.price == 3)
        // Every card has a name and a description in the String Catalog.
        for card in Card.all {
            #expect(card.name != "card.\(card.key).name")
            #expect(card.details != "card.\(card.key).description")
        }
    }

    @Test func rejectsTwoDiceWithoutRailwayStation() {
        let model = GameModel()
        model.start(names: ["A", "B"], seed: 7)
        model.rollDice(2)

        #expect(model.notice != nil)
        #expect(model.phase == .roll)
        #expect(model.log.last?.style == .warning)
    }

    /// A bought card flies to the buyer's table: the table shows the old count
    /// until it lands.
    @Test func boughtCardFliesUntilItLands() throws {
        let model = GameModel()
        model.start(names: ["A", "B"], seed: 3)
        model.rollDice(1)
        try #require(model.phase == .build)
        let wheat = Card.all.first { $0.key == "WheatField" }!
        try #require(model.canBuy(wheat))
        let buyer = model.activePlayer

        model.buy(wheat)

        let flight = try #require(model.flight)
        #expect(flight.player == buyer && flight.card == wheat)
        #expect(model.players[buyer].count(wheat) == 2)
        #expect(model.shownCount(wheat, of: model.players[buyer]) == 1)
        #expect(model.landingCount(wheat, of: buyer) == 0)

        model.land(flight)

        #expect(model.flight == nil)
        #expect(model.shownCount(wheat, of: model.players[buyer]) == 2)
        #expect(model.landingCount(wheat, of: buyer) == 1)
    }

    /// Bots alone play a game to the end, with no rejected moves.
    @Test func botsPlayAWholeGame() async throws {
        let model = GameModel()
        model.botDelay = .zero
        model.start(seats: [
            GameModel.Seat(name: "Easy", bot: .easy),
            GameModel.Seat(name: "Normal", bot: .normal),
            GameModel.Seat(name: "Also Normal", bot: .normal),
        ], seed: 11)

        await model.waitForBots()

        #expect(model.phase == .gameOver)
        let winner = try #require(model.winner)
        #expect(model.players[winner].landmarksBuilt == 4)
        #expect(!model.log.contains { $0.style == .warning })
    }

    /// A bot moves after a person's turn and hands the turn back; meanwhile
    /// the person can build nothing.
    @Test(arguments: [GameModel.BotLevel.easy, .normal, .hard])
    func botTakesItsTurnAfterThePerson(level: GameModel.BotLevel) async throws {
        let model = GameModel()
        model.botDelay = .zero
        model.start(seats: [GameModel.Seat(name: "Anna", bot: nil), GameModel.Seat(name: "Bot", bot: level)], seed: 5)
        #expect(model.isHumanTurn)

        model.rollDice(1)
        try #require(model.phase == .build)
        model.pass()

        #expect(model.activePlayer == 1)
        #expect(!model.isHumanTurn)
        #expect(Card.all.allSatisfy { !model.canBuy($0) })

        await model.waitForBots()

        #expect(model.activePlayer == 0)
        #expect(model.phase == .roll)
        #expect(model.isHumanTurn)
        #expect(model.log.contains { $0.text.contains("Bot") && $0.style == .dice })
        #expect(!model.log.contains { $0.style == .warning })
    }

    /// Leaving the game stops the bots: none moves in the next game.
    @Test func leavingStopsTheBots() async {
        let model = GameModel()
        model.botDelay = .seconds(60)
        model.start(seats: [GameModel.Seat(name: "Bot", bot: .normal), GameModel.Seat(name: "B", bot: nil)], seed: 2)
        model.leave()
        await model.waitForBots()
        #expect(!model.isPlaying)
        #expect(model.log.allSatisfy { $0.style == .turn })
    }

    /// Plays whole games through the model with simple bots, from the start to
    /// the victory screen, for 2, 3 and 4 players.
    @Test(arguments: [2, 3, 4])
    func playsAWholeGame(players: Int) throws {
        let model = GameModel()
        model.start(names: (1...players).map { "P\($0)" }, seed: UInt64(players * 1000))
        var rng = SplitMix(seed: UInt64(players))

        var steps = 0
        while model.phase != .gameOver && steps < 20_000 {
            steps += 1
            switch model.phase {
            case .roll:
                model.rollDice(model.canRollTwo && rng.next() % 2 == 0 ? 2 : 1)
            case .rerollDecision:
                rng.next() % 3 == 0 ? model.reroll() : model.keepRoll()
            case .businessSwap:
                if let choice = model.swapChoices.randomElement(using: &rng), rng.next() % 2 == 0 {
                    model.swap(choice)
                } else {
                    model.declineSwap()
                }
            case .build:
                // Landmarks first, then a random affordable card, sometimes nothing.
                if let landmark = Card.landmarks.first(where: model.canBuy) {
                    model.buy(landmark)
                } else if let card = model.buyable.randomElement(using: &rng), rng.next() % 4 != 0 {
                    model.buy(card)
                } else {
                    model.pass()
                }
            case .gameOver:
                break
            }
            #expect(model.notice == nil)
        }

        #expect(model.phase == .gameOver)
        let winner = try #require(model.winner)
        #expect(model.players[winner].landmarksBuilt == 4)
        #expect(model.log.last?.style == .win)
    }
}

/// A small seeded generator, so a failing game can be replayed.
struct SplitMix: RandomNumberGenerator {
    var state: UInt64
    init(seed: UInt64) { state = seed }

    mutating func next() -> UInt64 {
        state &+= 0x9E37_79B9_7F4A_7C15
        var z = state
        z = (z ^ (z >> 30)) &* 0xBF58_476D_1CE4_E5B9
        z = (z ^ (z >> 27)) &* 0x94D0_49BB_1331_11EB
        return z ^ (z >> 31)
    }
}
