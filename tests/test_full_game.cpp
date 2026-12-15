// Whole games: a scripted one up to the win, and random ones that check
// the invariants.

#include "testgame.h"

#include <catch2/catch_test_macros.hpp>

#include <random>

TEST_CASE("A player who builds all four landmarks wins", "[game]")
{
    TestGame game(2);
    game.setCoins(0, 60);

    QVector<int> winners;
    QObject::connect(&game.logic(), &GameLogic::gameWon, [&winners](int playerId) { winners.push_back(playerId); });

    const CardId landmarks[] = { CardId::RailwayStation, CardId::ShoppingMall,
                                 CardId::AmusementPark, CardId::RadioTower };
    for (CardId landmark : landmarks) {
        REQUIRE(winners.isEmpty());
        REQUIRE(game.logic().currentPlayerId() == 0);
        game.roll({1});
        game.buy(landmark);
        CHECK(game.player(0)->hasCard(landmark));

        if (landmark != CardId::RadioTower) {
            REQUIRE(game.logic().currentPlayerId() == 1);
            game.roll({1});
            game.skip();
        }
    }

    CHECK(winners == QVector<int>{ 0 });
    // 60 coins, minus 4 + 10 + 16 + 22 for the landmarks, plus a coin from
    // the Wheat Field on each of the 7 rolls.
    CHECK(game.coins(0) == 60 - 52 + 7);
}

TEST_CASE("Random games never make a balance negative", "[game][random]")
{
    for (unsigned seed = 1; seed <= 20; ++seed) {
        CAPTURE(seed);
        std::mt19937 random(seed);
        auto die = [&random]() { return int(random() % 6) + 1; };

        const int playerCount = 2 + int(seed % 3);
        TestGame game(playerCount);
        game.logic().setDieSource(die);

        // Decline every reroll the Radio Tower offers.
        QObject::connect(&game.logic(), &GameLogic::requestDiceRerollConfirmation,
                         &game.logic(), [&game](int, QVector<int> rolls) {
                             game.logic().receiveDiceRerollResponse(rolls, false);
                         });

        bool won = false;
        QObject::connect(&game.logic(), &GameLogic::gameWon, [&won](int) { won = true; });

        int purchaseFinished = 0;
        QObject::connect(&game.logic(), &GameLogic::finishPurchaseState, [&purchaseFinished](int) { ++purchaseFinished; });

        for (int turn = 0; turn < 300 && !won; ++turn) {
            auto active = game.player(game.logic().currentPlayerId());
            const int diceCount = active->hasCard(CardId::RailwayStation) ? 2 : 1;
            game.logic().handleRollDiceButtonClicked(diceCount);

            for (int id = 0; id < playerCount; ++id) {
                REQUIRE(game.coins(id) >= 0);
            }

            // Try a random card; skip when it cannot be bought.
            const auto cardId = CardId(random() % int(CardId::None));
            const int before = purchaseFinished;
            game.buy(cardId);
            if (purchaseFinished == before && !won) {
                game.skip();
            }
            REQUIRE(game.coins(game.logic().currentPlayerId()) >= 0);
        }
    }
}
