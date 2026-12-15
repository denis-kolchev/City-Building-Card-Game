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

        let flight = try #require(model.flights.first)
        #expect(model.flights.count == 1 && flight.from == nil)
        #expect(flight.player == buyer && flight.card == wheat)
        #expect(model.players[buyer].count(wheat) == 2)
        #expect(model.shownCount(wheat, of: model.players[buyer]) == 1)
        #expect(model.landingCount(wheat, of: buyer) == 0)

        model.land(flight)

        #expect(model.flights.isEmpty)
        #expect(model.shownCount(wheat, of: model.players[buyer]) == 2)
        #expect(model.landingCount(wheat, of: buyer) == 1)
    }

    /// A Business Center swap sends the two cards past each other: each table
    /// keeps the place of the card that leaves and holds back the one that
    /// comes, until they land.
    @Test func swappedCardsFlyBetweenTables() throws {
        let model = GameModel()
        model.start(names: ["A", "B", "C"], seed: 5)
        var rng = SplitMix(seed: 5)

        var steps = 0
        var swapped = false
        while !swapped && model.phase != .gameOver && steps < 20_000 {
            steps += 1
            model.flights.forEach(model.land)
            switch model.phase {
            case .roll:
                model.rollDice(model.canRollTwo && rng.next() % 2 == 0 ? 2 : 1)
            case .rerollDecision:
                model.keepRoll()
            case .businessSwap:
                // A swap of two different cards, so each table has one coming and one leaving.
                guard let choice = model.swapChoices.first(where: { $0.give != $0.take }) else {
                    model.declineSwap()
                    continue
                }
                let giver = model.activePlayer
                let gave = model.players[giver].count(choice.give)
                let had = model.players[choice.opponent].count(choice.take)
                let takenLandings = model.landingCount(choice.take, of: giver)
                let givenLandings = model.landingCount(choice.give, of: choice.opponent)

                model.swap(choice)
                swapped = true

                #expect(model.flights.count == 2)
                let out = try #require(model.flights.first { $0.card == choice.give })
                let back = try #require(model.flights.first { $0.card == choice.take })
                #expect(out.from == giver && out.player == choice.opponent)
                #expect(back.from == choice.opponent && back.player == giver)

                let giverNow = model.players[giver]
                let opponentNow = model.players[choice.opponent]
                #expect(giverNow.count(choice.give) == gave - 1)
                #expect(model.hasPlace(for: choice.give, on: giverNow))
                #expect(model.shownCount(choice.take, of: giverNow) == giverNow.count(choice.take) - 1)
                #expect(opponentNow.count(choice.take) == had - 1)
                #expect(model.hasPlace(for: choice.take, on: opponentNow))
                #expect(model.shownCount(choice.give, of: opponentNow) == opponentNow.count(choice.give) - 1)

                model.land(out)
                model.land(back)

                #expect(model.flights.isEmpty)
                #expect(model.hasPlace(for: choice.give, on: model.players[giver]) == model.players[giver].has(choice.give))
                #expect(model.landingCount(choice.take, of: giver) == takenLandings + 1)
                #expect(model.landingCount(choice.give, of: choice.opponent) == givenLandings + 1)
            case .build:
                // Business Center first, then landmarks, then a random card.
                let center = Card.all.first { $0.key == "BusinessCenter" }!
                if model.canBuy(center) {
                    model.buy(center)
                } else if let landmark = Card.landmarks.first(where: model.canBuy) {
                    model.buy(landmark)
                } else if let card = model.buyable.randomElement(using: &rng) {
                    model.buy(card)
                } else {
                    model.pass()
                }
            case .gameOver:
                break
            }
        }

        #expect(swapped)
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
