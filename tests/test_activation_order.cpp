// The order of income from the README: red cards of the opponents first,
// counterclockwise from the active player, then green, blue and purple.

#include "testgame.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Red cards are paid before the active player's income", "[order]")
{
    TestGame game(2);
    game.give(1, CardId::Cafe);
    game.setCoins(0, 0);
    game.setCoins(1, 0);

    game.roll({3});

    CHECK(game.coins(1) == 0); // nothing to take yet
    CHECK(game.coins(0) == 1); // the bakery pays after the cafe
}

TEST_CASE("Red cards of opponents resolve counterclockwise", "[order]")
{
    TestGame game(3);
    game.takeAway(0, CardId::Bakery);
    game.give(1, CardId::Cafe);
    game.give(2, CardId::Cafe);
    game.setCoins(0, 1);
    game.setCoins(1, 0);
    game.setCoins(2, 0);

    game.roll({3});

    // Turn order is 0 -> 1 -> 2, so counterclockwise from player 0 is 2, then 1.
    CHECK(game.coins(2) == 1);
    CHECK(game.coins(1) == 0);
    CHECK(game.coins(0) == 0);
}

TEST_CASE("Red cards resolve counterclockwise on any player's turn", "[order]")
{
    TestGame game(3);
    game.roll({1});
    game.skip(); // player 1 is active now
    REQUIRE(game.logic().currentPlayerId() == 1);

    game.takeAway(1, CardId::Bakery);
    game.give(0, CardId::Cafe);
    game.give(2, CardId::Cafe);
    game.setCoins(0, 0);
    game.setCoins(1, 1);
    game.setCoins(2, 0);

    game.roll({3});

    // Counterclockwise from player 1 is 0, then 2.
    CHECK(game.coins(0) == 1);
    CHECK(game.coins(2) == 0);
}

TEST_CASE("Blue cards pay every player", "[order]")
{
    TestGame game(3);

    game.roll({1});

    CHECK(game.coins(0) == 4);
    CHECK(game.coins(1) == 4);
    CHECK(game.coins(2) == 4);
}
