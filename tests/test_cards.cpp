// Effects of single cards. Every player starts with a Wheat Field (1),
// a Bakery (2-3) and 3 coins.

#include "testgame.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Stadium takes 2 coins from every opponent", "[cards][stadium]")
{
    TestGame game(3);
    game.give(0, CardId::Stadium);
    game.setCoins(0, 3);
    game.setCoins(1, 3);
    game.setCoins(2, 1);

    game.roll({3, 3});

    CHECK(game.coins(0) == 3 + 2 + 1);
    CHECK(game.coins(1) == 1);
    CHECK(game.coins(2) == 0); // pays what they have
}

TEST_CASE("Stadium of an opponent does nothing on my turn", "[cards][stadium]")
{
    TestGame game(2);
    game.give(1, CardId::Stadium);

    game.roll({3, 3});

    CHECK(game.coins(0) == 3);
    CHECK(game.coins(1) == 3);
}

TEST_CASE("TV Center takes 5 coins from the richest opponent", "[cards][tvcenter]")
{
    TestGame game(3);
    game.give(0, CardId::TVCenter);
    game.setCoins(0, 10); // the active player is the richest
    game.setCoins(1, 3);
    game.setCoins(2, 6);

    game.roll({3, 3});

    CHECK(game.coins(0) == 15);
    CHECK(game.coins(1) == 3);
    CHECK(game.coins(2) == 1);
}

TEST_CASE("TV Center takes what the richest opponent has", "[cards][tvcenter]")
{
    TestGame game(3);
    game.give(0, CardId::TVCenter);
    game.setCoins(0, 10);
    game.setCoins(1, 2);
    game.setCoins(2, 4);

    game.roll({3, 3});

    CHECK(game.coins(0) == 14);
    CHECK(game.coins(1) == 2);
    CHECK(game.coins(2) == 0);
}

TEST_CASE("Shopping Mall adds a coin to each bakery", "[cards][mall]")
{
    TestGame game(2);
    game.give(0, CardId::Bakery); // two bakeries in total
    game.give(0, CardId::ShoppingMall);

    game.roll({2});

    CHECK(game.coins(0) == 3 + 4); // the README example
}

TEST_CASE("Shopping Mall adds a coin to the owner's cafe", "[cards][mall]")
{
    TestGame game(2);
    game.give(1, CardId::Cafe);
    game.give(1, CardId::ShoppingMall);
    game.setCoins(0, 5);

    game.roll({3});

    CHECK(game.coins(1) == 3 + 2);
    CHECK(game.coins(0) == 5 - 2 + 1); // pays the cafe, then gets the bakery coin
}

TEST_CASE("Fruit Market pays 2 coins for each agricultural card", "[cards][data]")
{
    TestGame game(2);
    game.give(0, CardId::FruitMarket);
    game.give(0, CardId::AppleOrchard); // plus the starting Wheat Field

    game.roll({5, 6});

    CHECK(game.coins(0) == 3 + 2 * 2);
}

TEST_CASE("Cheese Factory pays 3 coins for each animal farm", "[cards]")
{
    TestGame game(2);
    game.give(0, CardId::CheeseFactory);
    game.give(0, CardId::AnimalFarm, 2);

    game.roll({3, 4});

    CHECK(game.coins(0) == 3 + 2 * 3);
}

TEST_CASE("Restaurant takes only what the active player has", "[cards]")
{
    TestGame game(2);
    game.give(1, CardId::Restaurant);
    game.setCoins(0, 1);

    game.roll({4, 5});

    CHECK(game.coins(0) == 0);
    CHECK(game.coins(1) == 3 + 1);
}

TEST_CASE("howManyCardsOfType counts copies of a card", "[player]")
{
    TestGame game(2);
    auto player = game.player(0);
    auto wheat = player->findCardById(CardId::WheatField);
    REQUIRE(wheat != nullptr);

    CHECK(player->howManyCardsOfType(wheat) == 1);

    game.give(0, CardId::WheatField, 2);
    CHECK(player->howManyCardsOfType(wheat) == 3);

    CHECK(player->howManyCardsOfType(game.newCard(CardId::Mine)) == 0);
}
