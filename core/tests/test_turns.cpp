// The turn: phases, what each phase accepts, buying, landmarks and winning.

#include "helpers.h"

using namespace cbcg;
using namespace cbcg::test;

TEST_CASE("A turn goes roll, build, next player", "[turns]")
{
    Game game(Game::initialState(2), dice({ 4 }));
    CHECK(game.state().phase == Phase::Roll);

    auto events = play(game, RollDice{ 1 });
    CHECK(game.state().phase == Phase::Build);
    CHECK(eventsOf<DiceRolled>(events) == std::vector<DiceRolled>{ { 0, 4, 0 } });
    CHECK(eventsOf<BuildStarted>(events).size() == 1);

    events = play(game, Pass{});
    CHECK(game.state().activePlayer == 1);
    CHECK(game.state().phase == Phase::Roll);
    CHECK(eventsOf<TurnStarted>(events) == std::vector<TurnStarted>{ { 1, false } });
}

TEST_CASE("Commands out of phase are rejected and change nothing", "[turns][phases]")
{
    Game game(Game::initialState(2), dice({ 4 }));
    const GameState before = game.state();

    CHECK(rejection(game.apply(Buy{ CardId::WheatField })) == RejectReason::WrongPhase);
    CHECK(rejection(game.apply(Pass{})) == RejectReason::WrongPhase);
    CHECK(rejection(game.apply(KeepRoll{})) == RejectReason::WrongPhase);
    CHECK(rejection(game.apply(Reroll{})) == RejectReason::WrongPhase);
    CHECK(rejection(game.apply(DeclineSwap{})) == RejectReason::WrongPhase);
    CHECK(game.state().players[0].coins == before.players[0].coins);
    CHECK(game.state().supply == before.supply);

    play(game, RollDice{ 1 });
    CHECK(rejection(game.apply(RollDice{ 1 })) == RejectReason::WrongPhase);
}

TEST_CASE("Two dice need the Railway Station", "[turns][railway]")
{
    Game game(Game::initialState(2), dice({}));

    CHECK(rejection(game.apply(RollDice{ 2 })) == RejectReason::NeedsRailwayStation);
    CHECK(rejection(game.apply(RollDice{ 0 })) == RejectReason::InvalidDiceCount);
    CHECK(rejection(game.apply(RollDice{ 3 })) == RejectReason::InvalidDiceCount);
}

TEST_CASE("Buying takes coins and a card from the market", "[turns][buy]")
{
    Game game(Game::initialState(2), dice({ 4 }));
    play(game, RollDice{ 1 });

    auto events = play(game, Buy{ CardId::Cafe });

    CHECK(coins(game, 0) == 3 - 2);
    CHECK(game.state().players[0].count(CardId::Cafe) == 1);
    CHECK(game.state().supply[index(CardId::Cafe)] == kEstablishmentSupply - 1);
    CHECK(eventsOf<CardBought>(events) == std::vector<CardBought>{ { 0, CardId::Cafe, 2 } });
    CHECK(game.state().activePlayer == 1);
}

TEST_CASE("Purchase rules", "[turns][buy]")
{
    auto state = Game::initialState(2);
    state.phase = Phase::Build;
    state.dice = { 4, 0 };

    SECTION("Not enough coins")
    {
        Game game(state, dice({}));
        CHECK(rejection(game.apply(Buy{ CardId::Mine })) == RejectReason::NotEnoughCoins);
    }
    SECTION("Sold out")
    {
        state.supply[index(CardId::Cafe)] = 0;
        Game game(state, dice({}));
        CHECK(rejection(game.apply(Buy{ CardId::Cafe })) == RejectReason::SoldOut);
    }
    SECTION("One landmark of each kind")
    {
        give(state, 0, CardId::RailwayStation);
        state.players[0].coins = 50;
        Game game(state, dice({}));
        CHECK(rejection(game.apply(Buy{ CardId::RailwayStation })) == RejectReason::AlreadyOwned);
    }
    SECTION("One purple card of each kind")
    {
        give(state, 0, CardId::Stadium);
        state.players[0].coins = 50;
        Game game(state, dice({}));
        CHECK(rejection(game.apply(Buy{ CardId::Stadium })) == RejectReason::AlreadyOwned);
        play(game, Buy{ CardId::TVCenter }); // a different purple card is fine
    }
    SECTION("Several copies of an ordinary card")
    {
        state.players[0].coins = 50;
        Game game(state, dice({ 4, 4 }));
        play(game, Buy{ CardId::WheatField });
        play(game, RollDice{ 1 }); // player 1
        play(game, Pass{});
        play(game, RollDice{ 1 });
        play(game, Buy{ CardId::WheatField });
        CHECK(game.state().players[0].count(CardId::WheatField) == 3);
    }
    SECTION("Unknown card")
    {
        Game game(state, dice({}));
        CHECK(rejection(game.apply(Buy{ CardId::None })) == RejectReason::UnknownCard);
    }
}

TEST_CASE("The market holds 6 establishments and a purple card per player", "[turns][buy]")
{
    const auto state = Game::initialState(4);

    CHECK(state.supply[index(CardId::WheatField)] == 6);
    CHECK(state.supply[index(CardId::Mine)] == 6);
    CHECK(state.supply[index(CardId::Stadium)] == 4);
    CHECK(state.supply[index(CardId::RailwayStation)] == 0);
    for (const PlayerState& player : state.players) {
        CHECK(player.coins == 3);
        CHECK(player.count(CardId::WheatField) == 1);
        CHECK(player.count(CardId::Bakery) == 1);
    }
}

TEST_CASE("Amusement Park gives another turn after a double", "[turns][park]")
{
    auto state = Game::initialState(2);
    give(state, 0, CardId::RailwayStation);
    give(state, 0, CardId::AmusementPark);
    Game game(state, dice({ 2, 2 }));

    play(game, RollDice{ 2 });
    auto events = play(game, Pass{});

    CHECK(game.state().activePlayer == 0);
    CHECK(eventsOf<TurnStarted>(events) == std::vector<TurnStarted>{ { 0, true } });
}

TEST_CASE("Amusement Park gives nothing without a double", "[turns][park]")
{
    auto state = Game::initialState(2);
    give(state, 0, CardId::RailwayStation);
    give(state, 0, CardId::AmusementPark);
    Game game(state, dice({ 2, 3 }));

    play(game, RollDice{ 2 });
    play(game, Pass{});

    CHECK(game.state().activePlayer == 1);
}

TEST_CASE("Amusement Park allows one purchase per turn", "[turns][park]")
{
    auto state = Game::initialState(2);
    give(state, 0, CardId::AmusementPark);
    state.players[0].coins = 10;
    Game game(state, dice({ 4 }));

    play(game, RollDice{ 1 });
    play(game, Buy{ CardId::WheatField });

    CHECK(game.state().activePlayer == 1);
}

TEST_CASE("A double without Amusement Park passes the turn", "[turns][park]")
{
    auto state = Game::initialState(2);
    give(state, 0, CardId::RailwayStation);
    Game game(state, dice({ 2, 2 }));

    play(game, RollDice{ 2 });
    play(game, Pass{});

    CHECK(game.state().activePlayer == 1);
}

TEST_CASE("Radio Tower: keep the roll", "[turns][radio]")
{
    auto state = Game::initialState(2);
    give(state, 0, CardId::RadioTower);
    Game game(state, dice({ 1 }));

    auto events = play(game, RollDice{ 1 });
    CHECK(game.state().phase == Phase::RerollDecision);
    CHECK(eventsOf<RerollOffered>(events).size() == 1);
    CHECK(coins(game, 0) == 3); // no income yet

    play(game, KeepRoll{});
    CHECK(coins(game, 0) == 4);
    CHECK(game.state().phase == Phase::Build);
}

TEST_CASE("Radio Tower: roll again, once per turn", "[turns][radio]")
{
    auto state = Game::initialState(2);
    give(state, 0, CardId::RadioTower);
    Game game(state, dice({ 6, 2, 3, 6 }));

    play(game, RollDice{ 1 }); // 6
    play(game, Reroll{});
    CHECK(game.state().phase == Phase::Roll);

    auto events = play(game, RollDice{ 1 }); // 2
    CHECK(eventsOf<RerollOffered>(events).empty());
    CHECK(coins(game, 0) == 4); // the bakery paid for the second roll
    play(game, Pass{});

    play(game, RollDice{ 1 }); // player 1 rolls 3
    play(game, Pass{});

    events = play(game, RollDice{ 1 }); // a new turn: the tower works again
    CHECK(eventsOf<RerollOffered>(events).size() == 1);
}

TEST_CASE("Building all four landmarks wins the game", "[turns][win]")
{
    auto state = Game::initialState(2);
    give(state, 0, CardId::RailwayStation);
    give(state, 0, CardId::ShoppingMall);
    give(state, 0, CardId::AmusementPark);
    state.players[0].coins = 22;
    Game game(state, dice({ 4 }));

    play(game, RollDice{ 1 });
    auto events = play(game, Buy{ CardId::RadioTower });

    CHECK(eventsOf<GameWon>(events) == std::vector<GameWon>{ { 0 } });
    CHECK(eventsOf<TurnStarted>(events).empty());
    CHECK(game.state().winner == 0);
    CHECK(game.state().phase == Phase::GameOver);
    CHECK(rejection(game.apply(RollDice{ 1 })) == RejectReason::GameOver);
    CHECK(game.legalCommands().empty());
}
