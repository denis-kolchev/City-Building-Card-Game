// Computer players: legal moves, whole games and sensible choices.

#include "helpers.h"

#include <cbcg/bot.h>

#include <cmath>

using namespace cbcg;
using namespace cbcg::test;

namespace {

/// Hard, with fewer rollouts so the tests stay quick.
BotSettings quickHard()
{
    BotSettings settings = botSettings(BotLevel::Hard);
    settings.rollouts = 4;
    settings.candidates = 3;
    return settings;
}

/// Plays a whole game with the given bots; returns the winner or -1.
int playBots(std::vector<BotSettings> seats, std::uint64_t seed, int maxSteps = 20'000)
{
    Game game(int(seats.size()), seed);
    std::vector<Bot> bots;
    for (std::size_t seat = 0; seat < seats.size(); ++seat) {
        bots.emplace_back(seats[seat], seed * 131 + seat);
    }
    for (int step = 0; step < maxSteps && game.state().phase != Phase::GameOver; ++step) {
        const Command command = bots[game.state().activePlayer].choose(game.state());
        REQUIRE_FALSE(isRejected(game.apply(command)));
    }
    return game.state().winner.value_or(-1);
}

Command choose(BotLevel level, const GameState& state, std::uint64_t seed = 1)
{
    return Bot(level, seed).choose(state);
}

} // namespace

TEST_CASE("Bots of every level play whole games with legal moves", "[bots]")
{
    const BotSettings easy = botSettings(BotLevel::Easy);
    const BotSettings normal = botSettings(BotLevel::Normal);

    for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        CAPTURE(seed);
        const int players = 2 + int(seed % 4);
        std::vector<BotSettings> seats;
        for (int seat = 0; seat < players; ++seat) {
            seats.push_back(seat % 2 == 0 ? normal : easy);
        }
        CHECK(playBots(seats, seed) >= 0);
    }
    CHECK(playBots({ quickHard(), normal }, 5) >= 0);
    CHECK(playBots({ quickHard(), easy, normal }, 6) >= 0);
}

TEST_CASE("A bot with the same seed makes the same choices", "[bots]")
{
    auto state = Game::initialState(3);
    setCoins(state, { 6, 3, 3 });
    state.phase = Phase::Build;
    for (const BotSettings& settings : { botSettings(BotLevel::Easy), botSettings(BotLevel::Normal), quickHard() }) {
        CHECK(Bot(settings, 42).choose(state) == Bot(settings, 42).choose(state));
    }
}

TEST_CASE("Normal bots beat Easy ones", "[bots]")
{
    const BotSettings easy = botSettings(BotLevel::Easy);
    const BotSettings normal = botSettings(BotLevel::Normal);
    int normalWins = 0;
    const int games = 60;
    for (int g = 0; g < games; ++g) {
        // Seats alternate, so going first favors neither.
        const bool normalFirst = g % 2 == 0;
        const int winner = normalFirst ? playBots({ normal, easy }, 1000 + g) : playBots({ easy, normal }, 1000 + g);
        normalWins += winner == (normalFirst ? 0 : 1) ? 1 : 0;
    }
    CHECK(normalWins > games * 55 / 100);
}

TEST_CASE("A bot builds the last landmark and wins", "[bots]")
{
    auto state = Game::initialState(2);
    for (CardId landmark : { CardId::RailwayStation, CardId::ShoppingMall, CardId::AmusementPark }) {
        give(state, 0, landmark);
    }
    setCoins(state, { 25, 3 });
    state.phase = Phase::Build;

    for (BotLevel level : { BotLevel::Easy, BotLevel::Normal, BotLevel::Hard }) {
        CHECK(choose(level, state) == Command{ Buy{ CardId::RadioTower } });
    }
}

TEST_CASE("A bot rolls the dice its cards need", "[bots]")
{
    auto state = Game::initialState(2);
    give(state, 0, CardId::RailwayStation);
    CHECK(choose(BotLevel::Normal, state) == Command{ RollDice{ 1 } }); // Wheat Field and Bakery: 1 to 3

    give(state, 0, CardId::Mine, 2); // 5 coins each on a 9
    CHECK(choose(BotLevel::Normal, state) == Command{ RollDice{ 2 } });
}

TEST_CASE("With the Radio Tower a bot rolls again only after a poor roll", "[bots]")
{
    auto state = Game::initialState(2);
    give(state, 0, CardId::RailwayStation);
    give(state, 0, CardId::RadioTower);
    give(state, 0, CardId::Mine, 2);
    state.phase = Phase::RerollDecision;

    state.dice = { 6, 3 }; // two Mines: 10 coins
    CHECK(choose(BotLevel::Normal, state) == Command{ KeepRoll{} });

    state.dice = { 6, 6 }; // nothing
    CHECK(choose(BotLevel::Normal, state) == Command{ Reroll{} });
}

TEST_CASE("With the Business Center a bot takes a card that pays more", "[bots]")
{
    auto state = Game::initialState(2);
    give(state, 0, CardId::BusinessCenter);
    give(state, 0, CardId::RailwayStation);
    give(state, 0, CardId::Mine, 2);
    give(state, 1, CardId::Mine);
    state.phase = Phase::BusinessSwap;
    state.dice = { 3, 3 };

    const Command command = choose(BotLevel::Normal, state);
    REQUIRE(std::holds_alternative<SwapCards>(command));
    const auto swap = std::get<SwapCards>(command);
    CHECK(swap.take == CardId::Mine);
    CHECK(swap.give != CardId::Mine);
}

TEST_CASE("The forecast counts the income of every roll", "[bots]")
{
    const auto state = Game::initialState(2);
    const auto result = forecast(state);
    REQUIRE(result.size() == 2);
    // Own turn: Wheat Field on 1, Bakery on 2 and 3. The opponent's turn: Wheat Field on 1.
    CHECK(std::abs(result[0].incomePerRound - (3.0 / 6 + 1.0 / 6)) < 1e-9);
    // 52 coins of landmarks, 3 in hand, and half a round for each of the four.
    CHECK(std::abs(result[0].roundsToWin - (49 / (4.0 / 6) + 4 * 0.5)) < 1e-9);
}
