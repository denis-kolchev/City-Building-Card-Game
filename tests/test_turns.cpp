// Turn flow: whose turn is next and which phase signals are sent.

#include "testgame.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Amusement Park gives another turn after a double", "[turns][park]")
{
    TestGame game(2);
    game.give(0, CardId::RailwayStation);
    game.give(0, CardId::AmusementPark);

    game.roll({2, 2});
    game.skip();

    CHECK(game.logic().currentPlayerId() == 0);
}

TEST_CASE("Amusement Park gives nothing without a double", "[turns][park]")
{
    TestGame game(2);
    game.give(0, CardId::RailwayStation);
    game.give(0, CardId::AmusementPark);

    game.roll({2, 3});
    game.skip();

    CHECK(game.logic().currentPlayerId() == 1);
}

TEST_CASE("Amusement Park does not allow a second purchase", "[turns][park]")
{
    TestGame game(2);
    game.give(0, CardId::AmusementPark);

    // A full round, so the park is in effect from the start of player 0's turn.
    game.roll({4});
    game.skip();
    game.roll({4});
    game.skip();
    REQUIRE(game.logic().currentPlayerId() == 0);

    game.setCoins(0, 10);
    game.roll({4});
    game.buy(CardId::WheatField);

    CHECK(game.coins(0) == 10 - 1); // nothing pays on 4
    CHECK(game.logic().currentPlayerId() == 1);
}

TEST_CASE("A double without Amusement Park passes the turn", "[turns][park]")
{
    TestGame game(2);
    game.give(0, CardId::RailwayStation);

    game.roll({2, 2});
    game.skip();

    CHECK(game.logic().currentPlayerId() == 1);
}

TEST_CASE("The income phase ends once per roll", "[turns][signals]")
{
    TestGame game(2);
    int finished = 0;
    QObject::connect(&game.logic(), &GameLogic::finishIncomeState, [&finished](int) { ++finished; });

    game.roll({1});
    pumpEvents(300); // let any delayed signal fire

    CHECK(finished == 1);
}

TEST_CASE("The purchase phase ends once per purchase", "[turns][signals]")
{
    TestGame game(2);
    int finished = 0;
    QObject::connect(&game.logic(), &GameLogic::finishPurchaseState, [&finished](int) { ++finished; });

    game.roll({1});
    game.buy(CardId::WheatField);

    CHECK(finished == 1);
}

TEST_CASE("The purchase phase ends once per skip", "[turns][signals]")
{
    TestGame game(2);
    int finished = 0;
    QObject::connect(&game.logic(), &GameLogic::finishPurchaseState, [&finished](int) { ++finished; });

    game.roll({1});
    game.skip();

    CHECK(finished == 1);
}
