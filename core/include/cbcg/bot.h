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
// the rules themselves: every roll total is paid out on a copy of the state.

#include "game.h"

#include <cstdint>
#include <random>
#include <vector>

namespace cbcg {

enum class BotLevel : std::uint8_t {
    Easy,   // like Normal, but often settles for a worse card
    Normal, // counts the coins each card brings and builds what wins soonest
    Hard,   // plays the best few choices to the end of the game many times
};

inline constexpr int kBotLevelCount = 3;

/// How a bot weighs its choices. The levels are presets of these.
struct BotSettings {
    /// Rounds that one missing landmark adds to the estimate of the rounds to
    /// win: landmarks are bought one per turn.
    double roundsPerLandmark = 0.5;
    /// Picks at random among choices that are at most this much worse than
    /// the best one (a fraction of the best score), so games vary. Large
    /// values make the bot weaker.
    double tolerance = 0;
    /// Building: plays each of the `candidates` best-looking choices to the
    /// end this many times, with random dice and Normal bots in every seat,
    /// and takes the one that wins most often. 0 trusts the estimate.
    int rollouts = 0;
    int candidates = 5;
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
    Command chooseRoll(const GameState& state);
    Command chooseReroll(const GameState& state);
    Command chooseSwap(const GameState& state, const std::vector<Command>& legal);
    Command chooseBuild(const GameState& state, const std::vector<Command>& legal);

    struct Option {
        Command command;
        double score; // lower is better
    };
    Command pick(const std::vector<Option>& options);
    Command pickByRollouts(const GameState& state, std::vector<Option> options);

    BotSettings m_settings;
    std::mt19937_64 m_random;
};

} // namespace cbcg
