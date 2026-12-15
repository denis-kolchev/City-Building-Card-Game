// Income: what each card pays, and in which order. Every player starts with
// a Wheat Field (1), a Bakery (2-3) and 3 coins.

#include "helpers.h"

using namespace cbcg;
using namespace cbcg::test;

TEST_CASE("Blue cards pay every player", "[income]")
{
    Game game(Game::initialState(3), dice({ 1 }));

    play(game, RollDice{ 1 });

    CHECK(coins(game, 0) == 4);
    CHECK(coins(game, 1) == 4);
    CHECK(coins(game, 2) == 4);
}

TEST_CASE("Green cards pay only the active player", "[income]")
{
    Game game(Game::initialState(2), dice({ 2 }));

    play(game, RollDice{ 1 });

    CHECK(coins(game, 0) == 4);
    CHECK(coins(game, 1) == 3);
}

TEST_CASE("Mine and Apple Orchard pay 5 and 3", "[income]")
{
    auto state = Game::initialState(2);
    give(state, 0, CardId::RailwayStation);
    give(state, 1, CardId::RailwayStation);
    give(state, 1, CardId::Mine);
    give(state, 1, CardId::AppleOrchard, 2);
    Game game(state, dice({ 4, 5, 5, 5 }));

    play(game, RollDice{ 2 }); // 9 on player 0's turn: the Mine pays too
    CHECK(coins(game, 1) == 3 + 5);
    play(game, Pass{});

    play(game, RollDice{ 2 }); // 10: two orchards
    CHECK(coins(game, 1) == 3 + 5 + 2 * 3);
}

TEST_CASE("Stadium takes 2 coins from every opponent", "[income][purple]")
{
    auto state = Game::initialState(3);
    give(state, 0, CardId::Stadium);
    give(state, 0, CardId::RailwayStation);
    setCoins(state, { 3, 3, 1 });
    Game game(state, dice({ 3, 3 }));

    play(game, RollDice{ 2 });

    CHECK(coins(game, 0) == 3 + 2 + 1);
    CHECK(coins(game, 1) == 1);
    CHECK(coins(game, 2) == 0); // pays what they have
}

TEST_CASE("Stadium of an opponent does nothing on my turn", "[income][purple]")
{
    auto state = Game::initialState(2);
    give(state, 1, CardId::Stadium);
    give(state, 0, CardId::RailwayStation);
    Game game(state, dice({ 3, 3 }));

    play(game, RollDice{ 2 });

    CHECK(coins(game, 0) == 3);
    CHECK(coins(game, 1) == 3);
}

TEST_CASE("TV Center takes 5 coins from the richest opponent", "[income][purple]")
{
    auto state = Game::initialState(3);
    give(state, 0, CardId::TVCenter);
    give(state, 0, CardId::RailwayStation);
    setCoins(state, { 10, 3, 6 }); // the active player is the richest
    Game game(state, dice({ 3, 3 }));

    play(game, RollDice{ 2 });

    CHECK(coins(game, 0) == 15);
    CHECK(coins(game, 1) == 3);
    CHECK(coins(game, 2) == 1);
}

TEST_CASE("TV Center takes what the richest opponent has", "[income][purple]")
{
    auto state = Game::initialState(3);
    give(state, 0, CardId::TVCenter);
    give(state, 0, CardId::RailwayStation);
    setCoins(state, { 10, 2, 4 });
    Game game(state, dice({ 3, 3 }));

    play(game, RollDice{ 2 });

    CHECK(coins(game, 0) == 14);
    CHECK(coins(game, 2) == 0);
}

TEST_CASE("TV Center on a tie takes from the next player", "[income][purple]")
{
    auto state = Game::initialState(3);
    give(state, 1, CardId::TVCenter);
    give(state, 1, CardId::RailwayStation);
    setCoins(state, { 6, 0, 6 });
    state.activePlayer = 1;
    Game game(state, dice({ 3, 3 }));

    play(game, RollDice{ 2 });

    CHECK(coins(game, 2) == 1); // player 2 comes right after player 1
    CHECK(coins(game, 0) == 6);
}

TEST_CASE("Shopping Mall adds a coin to each bakery", "[income][mall]")
{
    auto state = Game::initialState(2);
    give(state, 0, CardId::Bakery); // two in total
    give(state, 0, CardId::ShoppingMall);
    Game game(state, dice({ 2 }));

    play(game, RollDice{ 1 });

    CHECK(coins(game, 0) == 3 + 4); // the README example
}

TEST_CASE("Shopping Mall adds a coin to the owner's cafe", "[income][mall]")
{
    auto state = Game::initialState(2);
    give(state, 1, CardId::Cafe);
    give(state, 1, CardId::ShoppingMall);
    setCoins(state, { 5, 3 });
    Game game(state, dice({ 3 }));

    play(game, RollDice{ 1 });

    CHECK(coins(game, 1) == 3 + 2);
    CHECK(coins(game, 0) == 5 - 2 + 1); // pays the cafe, then gets the bakery coin
}

TEST_CASE("Fruit Market pays 2 coins for each agricultural card", "[income]")
{
    auto state = Game::initialState(2);
    give(state, 0, CardId::FruitMarket);
    give(state, 0, CardId::AppleOrchard); // plus the starting Wheat Field
    give(state, 0, CardId::RailwayStation);
    Game game(state, dice({ 5, 6 }));

    play(game, RollDice{ 2 });

    CHECK(coins(game, 0) == 3 + 2 * 2);
}

TEST_CASE("Cheese Factory pays 3 coins for each animal farm", "[income]")
{
    auto state = Game::initialState(2);
    give(state, 0, CardId::CheeseFactory);
    give(state, 0, CardId::AnimalFarm, 2);
    give(state, 0, CardId::RailwayStation);
    Game game(state, dice({ 3, 4 }));

    play(game, RollDice{ 2 });

    CHECK(coins(game, 0) == 3 + 2 * 3);
}

TEST_CASE("Furniture Factory pays 3 coins for each forest and mine", "[income]")
{
    auto state = Game::initialState(2);
    give(state, 0, CardId::FurnitureFactory);
    give(state, 0, CardId::Forest);
    give(state, 0, CardId::Mine);
    give(state, 0, CardId::RailwayStation);
    Game game(state, dice({ 4, 4 }));

    play(game, RollDice{ 2 });

    CHECK(coins(game, 0) == 3 + 2 * 3);
}

TEST_CASE("Restaurant takes only what the active player has", "[income]")
{
    auto state = Game::initialState(2);
    give(state, 1, CardId::Restaurant);
    give(state, 0, CardId::RailwayStation);
    setCoins(state, { 1, 3 });
    Game game(state, dice({ 4, 5 }));

    auto events = play(game, RollDice{ 2 });

    CHECK(coins(game, 0) == 0);
    CHECK(coins(game, 1) == 3 + 1);
    CHECK(eventsOf<CoinsPaid>(events) == std::vector<CoinsPaid>{ { 0, 1, 1, CardId::Restaurant } });
}

TEST_CASE("Red cards are paid before the active player's income", "[income][order]")
{
    auto state = Game::initialState(2);
    give(state, 1, CardId::Cafe);
    setCoins(state, { 0, 0 });
    Game game(state, dice({ 3 }));

    play(game, RollDice{ 1 });

    CHECK(coins(game, 1) == 0); // nothing to take yet
    CHECK(coins(game, 0) == 1); // the bakery pays after the cafe
}

TEST_CASE("Red cards of opponents resolve counterclockwise", "[income][order]")
{
    auto state = Game::initialState(3);
    takeAway(state, 0, CardId::Bakery);
    give(state, 1, CardId::Cafe);
    give(state, 2, CardId::Cafe);
    setCoins(state, { 1, 0, 0 });
    Game game(state, dice({ 3 }));

    play(game, RollDice{ 1 });

    // Turn order is 0 -> 1 -> 2, so counterclockwise from player 0 is 2, then 1.
    CHECK(coins(game, 2) == 1);
    CHECK(coins(game, 1) == 0);
}

TEST_CASE("Red cards resolve counterclockwise on any player's turn", "[income][order]")
{
    auto state = Game::initialState(4);
    state.activePlayer = 2;
    takeAway(state, 2, CardId::Bakery);
    give(state, 0, CardId::Cafe);
    give(state, 1, CardId::Cafe);
    give(state, 3, CardId::Cafe);
    setCoins(state, { 0, 0, 2, 0 });
    Game game(state, dice({ 3 }));

    auto events = play(game, RollDice{ 1 });

    // Counterclockwise from player 2: 1, 0, 3.
    const std::vector<CoinsPaid> expected{
        { 2, 1, 1, CardId::Cafe },
        { 2, 0, 1, CardId::Cafe },
        { 2, 3, 0, CardId::Cafe },
    };
    CHECK(eventsOf<CoinsPaid>(events) == expected);
}

TEST_CASE("Each copy of a card pays", "[income]")
{
    auto state = Game::initialState(2);
    give(state, 0, CardId::WheatField, 2); // three in total
    Game game(state, dice({ 1 }));

    play(game, RollDice{ 1 });

    CHECK(coins(game, 0) == 3 + 3);
}
