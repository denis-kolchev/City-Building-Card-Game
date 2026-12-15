#pragma once

// Computer players. A bot looks at the state and picks one legal command for
// the active player; the game applies it like any other command:
//
//     cbcg::Bot bot(cbcg::BotLevel::Normal, seed);
//     while (game.state().activePlayer == botSeat && game.state().phase != cbcg::Phase::GameOver) {
//         game.apply(bot.choose(game.state()));
//     }
//
// Bots see only the state, never the dice to come. They measure income with
// the rules themselves: every roll total is played on a copy of the game.

#include "game.h"

#include <cstdint>
#include <random>
#include <vector>

namespace cbcg {

enum class BotLevel : std::uint8_t {
    Easy,   // plays by simple habits: landmarks when it can, random cards otherwise
    Normal, // counts the coins each card brings and builds what wins soonest
    Hard,   // also plans the next card and slows down the leading opponent
};

inline constexpr int kBotLevelCount = 3;

/// How a bot weighs its choices. The levels are presets of these.
struct BotSettings {
    /// Plays by habits instead of counting; the other settings are then unused.
    bool habits = false;
    /// Rounds that one missing landmark adds to the estimate of the rounds to
    /// win: landmarks are bought one per turn.
    double roundsPerLandmark = 0.5;
    /// How much an opponent's gain counts against the bot's own: 0 ignores the
    /// opponents, 1 counts their gain like the bot's loss.
    double opponentWeight = 0;
    /// Also considers which establishment to buy on the next turn, so cards
    /// that work together (a Cheese Factory and Animal Farms) are seen.
    bool lookAhead = false;
    /// Picks at random among choices that are at most this much worse than
    /// the best one (a fraction of the best score), so games vary.
    double tolerance = 0;
};

BotSettings botSettings(BotLevel level);

/// What a player can expect from now on, as the bots see it.
struct Forecast {
    /// Expected coins over one round: the player's own turn and every
    /// opponent's turn, each player rolling the dice that pay them most.
    double incomePerRound = 0;
    /// About how many rounds until all four landmarks are built; 0 once they are.
    double roundsToWin = 0;
};

/// The forecast for each player of the state.
std::vector<Forecast> forecast(const GameState& state, double roundsPerLandmark = 0.5);

class Bot {
public:
    explicit Bot(BotLevel level, std::uint64_t seed = 0);
    Bot(BotSettings settings, std::uint64_t seed);

    /// A legal command for the active player. In GameOver there is none: Pass,
    /// which the game rejects.
    Command choose(const GameState& state);

    const BotSettings& settings() const { return m_settings; }

private:
    Command chooseByHabit(const GameState& state, const std::vector<Command>& legal);
    Command chooseRoll(const GameState& state);
    Command chooseReroll(const GameState& state);
    Command chooseSwap(const GameState& state, const std::vector<Command>& legal);
    Command chooseBuild(const GameState& state, const std::vector<Command>& legal);

    struct Option {
        Command command;
        double score; // lower is better
    };
    Command pick(const std::vector<Option>& options);
    bool randomChance(double probability);

    BotSettings m_settings;
    std::mt19937_64 m_random;
};

} // namespace cbcg
