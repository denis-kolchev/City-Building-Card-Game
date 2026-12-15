// Business Center: on a 6 the owner may swap one establishment with an opponent.

#include "helpers.h"

using namespace cbcg;
using namespace cbcg::test;

namespace {

GameState businessCenterState()
{
    auto state = Game::initialState(3);
    give(state, 0, CardId::BusinessCenter);
    give(state, 0, CardId::RailwayStation);
    give(state, 2, CardId::Mine);
    return state;
}

} // namespace

TEST_CASE("Business Center offers a swap on a 6", "[business]")
{
    Game game(businessCenterState(), dice({ 2, 4 }));

    auto events = play(game, RollDice{ 2 });

    CHECK(game.state().phase == Phase::BusinessSwap);
    CHECK(eventsOf<SwapOffered>(events) == std::vector<SwapOffered>{ { 0 } });
    CHECK(eventsOf<BuildStarted>(events).empty());
    CHECK(rejection(game.apply(Buy{ CardId::WheatField })) == RejectReason::WrongPhase);
}

TEST_CASE("Business Center swaps the chosen cards", "[business]")
{
    Game game(businessCenterState(), dice({ 2, 4 }));
    play(game, RollDice{ 2 });

    auto events = play(game, SwapCards{ 2, CardId::Bakery, CardId::Mine });

    const auto& players = game.state().players;
    CHECK(players[0].count(CardId::Bakery) == 0);
    CHECK(players[0].count(CardId::Mine) == 1);
    CHECK(players[2].count(CardId::Bakery) == 2);
    CHECK(players[2].count(CardId::Mine) == 0);
    CHECK(eventsOf<CardsSwapped>(events) == std::vector<CardsSwapped>{ { 0, 2, CardId::Bakery, CardId::Mine } });
    CHECK(game.state().phase == Phase::Build);
}

TEST_CASE("Business Center can be declined", "[business]")
{
    Game game(businessCenterState(), dice({ 2, 4 }));
    play(game, RollDice{ 2 });
    const auto before = game.state().players;

    play(game, DeclineSwap{});

    CHECK(game.state().phase == Phase::Build);
    CHECK(game.state().players[0].cards == before[0].cards);
}

TEST_CASE("Business Center rejects invalid swaps", "[business]")
{
    Game game(businessCenterState(), dice({ 2, 4 }));
    play(game, RollDice{ 2 });

    CHECK(rejection(game.apply(SwapCards{ 0, CardId::Bakery, CardId::WheatField })) == RejectReason::InvalidSwap); // with yourself
    CHECK(rejection(game.apply(SwapCards{ 7, CardId::Bakery, CardId::Mine })) == RejectReason::InvalidSwap);      // no such player
    CHECK(rejection(game.apply(SwapCards{ 2, CardId::Cafe, CardId::Mine })) == RejectReason::InvalidSwap);        // not yours
    CHECK(rejection(game.apply(SwapCards{ 1, CardId::Bakery, CardId::Mine })) == RejectReason::InvalidSwap);      // not theirs
    CHECK(rejection(game.apply(SwapCards{ 2, CardId::BusinessCenter, CardId::Mine })) == RejectReason::InvalidSwap);
    CHECK(rejection(game.apply(SwapCards{ 2, CardId::RailwayStation, CardId::Mine })) == RejectReason::InvalidSwap);
    CHECK(game.state().phase == Phase::BusinessSwap);
}

TEST_CASE("Business Center runs after the other purple cards", "[business]")
{
    auto state = businessCenterState();
    give(state, 0, CardId::Stadium);
    Game game(state, dice({ 3, 3 }));

    auto events = play(game, RollDice{ 2 });

    CHECK(eventsOf<CoinsPaid>(events).size() == 2); // the Stadium paid first
    CHECK(game.state().phase == Phase::BusinessSwap);
}

TEST_CASE("Business Center of an opponent does nothing", "[business]")
{
    auto state = businessCenterState();
    state.activePlayer = 1;
    give(state, 1, CardId::RailwayStation);
    Game game(state, dice({ 2, 4 }));

    play(game, RollDice{ 2 });

    CHECK(game.state().phase == Phase::Build);
}
