// Whole games: legal commands, determinism and invariants.

#include "helpers.h"

#include <algorithm>
#include <random>

using namespace cbcg;
using namespace cbcg::test;

namespace {

int totalCards(const GameState& state, CardId card)
{
    int total = state.supply[index(card)];
    for (const PlayerState& player : state.players) {
        total += player.count(card);
    }
    return total;
}

/// Plays a game with random legal commands; returns every event.
std::vector<Event> playRandomGame(int playerCount, std::uint64_t seed, int maxCommands = 5000)
{
    Game game(playerCount, seed);
    std::mt19937_64 choices(seed * 7919 + 1);
    std::vector<Event> all;

    const auto initial = game.state();
    for (int step = 0; step < maxCommands && game.state().phase != Phase::GameOver; ++step) {
        const auto legal = game.legalCommands();
        REQUIRE_FALSE(legal.empty());
        const Command command = legal[choices() % legal.size()];

        auto events = game.apply(command);
        REQUIRE_FALSE(isRejected(events));
        all.insert(all.end(), events.begin(), events.end());

        for (const PlayerState& player : game.state().players) {
            REQUIRE(player.coins >= 0);
        }
        for (const CardInfo& info : kCards) {
            if (!isLandmark(info.id)) {
                // Cards move between the market and the players; none appear or vanish.
                REQUIRE(totalCards(game.state(), info.id) == totalCards(initial, info.id));
            }
        }
    }
    return all;
}

} // namespace

TEST_CASE("Random games accept every legal command and keep the invariants", "[games]")
{
    for (std::uint64_t seed = 1; seed <= 50; ++seed) {
        CAPTURE(seed);
        playRandomGame(2 + int(seed % 4), seed);
    }
}

TEST_CASE("Every command not listed as legal is rejected", "[games]")
{
    std::vector<Command> all{ RollDice{ 1 }, RollDice{ 2 }, KeepRoll{}, Reroll{}, Pass{}, DeclineSwap{} };
    for (const CardInfo& info : kCards) {
        all.push_back(Buy{ info.id });
    }

    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Game game(3, seed);
        std::mt19937_64 choices(seed);
        for (int step = 0; step < 300 && game.state().phase != Phase::GameOver; ++step) {
            const auto legal = game.legalCommands();
            for (const Command& command : all) {
                const bool isLegal = std::find(legal.begin(), legal.end(), command) != legal.end();
                Game copy = game;
                CHECK(isRejected(copy.apply(command)) == !isLegal);
            }
            game.apply(legal[choices() % legal.size()]);
        }
    }
}

TEST_CASE("The same seed and commands give the same game", "[games]")
{
    CHECK(playRandomGame(4, 42) == playRandomGame(4, 42));
    CHECK(playRandomGame(4, 42) != playRandomGame(4, 43));
}

TEST_CASE("Seeded dice show every value from 1 to 6", "[games]")
{
    Game game(2, 123);
    std::array<int, 7> seen{};
    for (int i = 0; i < 600; ++i) {
        auto events = game.apply(RollDice{ 1 });
        const auto rolled = eventsOf<DiceRolled>(events);
        REQUIRE(rolled.size() == 1);
        ++seen[rolled.front().die1];
        if (game.state().phase == Phase::Build) {
            game.apply(Pass{});
        }
    }
    CHECK(seen[0] == 0);
    for (int value = 1; value <= 6; ++value) {
        CHECK(seen[value] > 50);
    }
}

TEST_CASE("A scripted game up to the win", "[games]")
{
    auto state = Game::initialState(2);
    state.players[0].coins = 60;
    Game game(state, dice({ 1, 1, 1, 1, 1, 1, 1 }));

    const CardId landmarks[] = { CardId::RailwayStation, CardId::ShoppingMall,
                                 CardId::AmusementPark, CardId::RadioTower };
    for (CardId landmark : landmarks) {
        REQUIRE(game.state().activePlayer == 0);
        play(game, RollDice{ 1 });
        play(game, Buy{ landmark });
        if (landmark != CardId::RadioTower) {
            play(game, RollDice{ 1 });
            play(game, Pass{});
        }
    }

    CHECK(game.state().winner == 0);
    // 60 coins, minus 4 + 10 + 16 + 22, plus the Wheat Field on each of 7 rolls.
    CHECK(coins(game, 0) == 60 - 52 + 7);
}
