#include "cbcg/bot.h"

#include "income.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cbcg {

namespace {

constexpr int kMaxTotal = 12;

/// Below this the rounds to win stop meaning anything; keeps them finite.
constexpr double kMinIncome = 0.1;

/// Amusement Park: with two dice a double, 1 time in 6, gives another turn,
/// so a turn is worth 1 + 1/6 + 1/36 + ... = 6/5 turns.
constexpr double kAmusementParkTurns = 6.0 / 5.0;

/// The chance to roll `total` with `count` dice.
double chance(int count, int total)
{
    if (count == 1) {
        return total >= 1 && total <= 6 ? 1.0 / 6.0 : 0.0;
    }
    if (total < 2 || total > kMaxTotal) {
        return 0.0;
    }
    return (6 - std::abs(total - 7)) / 36.0;
}

/// How everyone's coins change if the active player keeps the roll.
std::vector<int> keepIncome(const GameState& state)
{
    GameState after = state;
    detail::payIncome(after, nullptr);
    std::vector<int> changes(state.players.size());
    for (std::size_t i = 0; i < changes.size(); ++i) {
        changes[i] = after.players[i].coins - state.players[i].coins;
    }
    return changes;
}

GameState withCard(GameState state, int player, CardId card)
{
    PlayerState& owner = state.players[player];
    owner.coins -= cardInfo(card).price;
    ++owner.cards[index(card)];
    if (!isLandmark(card)) {
        --state.supply[index(card)];
    }
    return state;
}

bool hasAllLandmarks(const PlayerState& player)
{
    return std::all_of(kLandmarks.begin(), kLandmarks.end(), [&player](CardId id) { return player.has(id); });
}

/// The income of every roll total for every player, and what follows from it.
class Analysis {
public:
    explicit Analysis(const GameState& state)
        : m_state(state)
        , m_playerCount(int(state.players.size()))
        , m_gains(std::size_t(m_playerCount) * (kMaxTotal + 1) * m_playerCount, 0)
        , m_dice(m_playerCount, 1)
    {
        // Every roll total of every player, paid by the rules on a scratch copy.
        GameState scratch = state;
        for (int roller = 0; roller < m_playerCount; ++roller) {
            scratch.activePlayer = roller;
            for (int total = 1; total <= kMaxTotal; ++total) {
                scratch.dice = total <= 6 ? std::array{ total, 0 } : std::array{ 6, total - 6 };
                for (int player = 0; player < m_playerCount; ++player) {
                    scratch.players[player].coins = state.players[player].coins;
                }
                detail::payIncome(scratch, nullptr);
                for (int player = 0; player < m_playerCount; ++player) {
                    m_gains[slot(roller, total, player)] = scratch.players[player].coins - state.players[player].coins;
                }
            }
        }
        for (int player = 0; player < m_playerCount; ++player) {
            m_dice[player] = bestDice(player);
        }
    }

    /// What `who` gets when `roller` rolls `total`.
    int gain(int roller, int total, int who) const { return m_gains[slot(roller, total, who)]; }

    /// The roller's expected coins from rolling `count` dice.
    double rollValue(int roller, int count) const
    {
        double value = 0;
        for (int total = 1; total <= kMaxTotal; ++total) {
            value += chance(count, total) * gain(roller, total, roller);
        }
        if (count == 2 && has(roller, CardId::AmusementPark)) {
            value *= kAmusementParkTurns;
        }
        return value;
    }

    int bestDice(int player) const
    {
        if (!has(player, CardId::RailwayStation)) {
            return 1;
        }
        return rollValue(player, 2) > rollValue(player, 1) ? 2 : 1;
    }

    /// The best roll value with no Radio Tower left.
    double freshRoll(int player) const { return rollValue(player, bestDice(player)); }

    /// Expected coins of a player's own turn.
    double ownTurn(int player) const
    {
        const double plain = freshRoll(player);
        if (!has(player, CardId::RadioTower)) {
            return plain;
        }
        // Radio Tower: a roll worth less than a fresh one is thrown again.
        double best = plain;
        for (int count = 1; count <= (has(player, CardId::RailwayStation) ? 2 : 1); ++count) {
            double value = 0;
            for (int total = 1; total <= kMaxTotal; ++total) {
                value += chance(count, total) * std::max<double>(gain(player, total, player), plain);
            }
            if (count == 2 && has(player, CardId::AmusementPark)) {
                value *= kAmusementParkTurns;
            }
            best = std::max(best, value);
        }
        return best;
    }

    double incomePerRound(int player) const
    {
        double income = ownTurn(player);
        for (int roller = 0; roller < m_playerCount; ++roller) {
            if (roller == player) {
                continue;
            }
            for (int total = 1; total <= kMaxTotal; ++total) {
                income += chance(m_dice[roller], total) * gain(roller, total, player);
            }
        }
        return income;
    }

    /// Rounds to save up for the missing landmarks, plus `roundsPerLandmark`
    /// for each.
    double roundsToWin(int player, double roundsPerLandmark) const
    {
        const PlayerState& state = m_state.players[player];
        int missing = 0;
        int cost = 0;
        for (CardId landmark : kLandmarks) {
            if (!state.has(landmark)) {
                ++missing;
                cost += cardInfo(landmark).price;
            }
        }
        if (missing == 0) {
            return 0;
        }
        const double gap = std::max(0, cost - state.coins);
        return gap / std::max(incomePerRound(player), kMinIncome) + roundsPerLandmark * missing;
    }

private:
    bool has(int player, CardId card) const { return m_state.players[player].has(card); }

    std::size_t slot(int roller, int total, int player) const
    {
        return (std::size_t(roller) * (kMaxTotal + 1) + total) * m_playerCount + player;
    }

    const GameState& m_state;
    int m_playerCount;
    std::vector<int> m_gains; // by slot(roller, total, player)
    std::vector<int> m_dice;                                           // the dice each player rolls
};

/// How good the state is for `player`: the rounds to win; lower is better.
double score(const GameState& state, int player, const BotSettings& settings)
{
    return Analysis(state).roundsToWin(player, settings.roundsPerLandmark);
}

/// Steps after which a rollout counts as lost; games end long before.
constexpr int kRolloutSteps = 5000;

} // namespace

BotSettings botSettings(BotLevel level)
{
    switch (level) {
    case BotLevel::Easy:   return BotSettings{ .tolerance = 0.15 };
    case BotLevel::Normal: return BotSettings{ .tolerance = 0.03 };
    case BotLevel::Hard:   return BotSettings{ .tolerance = 0, .rollouts = 40, .candidates = 5 };
    }
    return {};
}

std::vector<Forecast> forecast(const GameState& state, double roundsPerLandmark)
{
    const Analysis analysis(state);
    std::vector<Forecast> result(state.players.size());
    for (int player = 0; player < int(result.size()); ++player) {
        result[player].incomePerRound = analysis.incomePerRound(player);
        result[player].roundsToWin = analysis.roundsToWin(player, roundsPerLandmark);
    }
    return result;
}

Bot::Bot(BotLevel level, std::uint64_t seed)
    : Bot(botSettings(level), seed)
{
}

Bot::Bot(BotSettings settings, std::uint64_t seed)
    : m_settings(settings)
    , m_random(seed)
{
}

Command Bot::choose(const GameState& state)
{
    // Legal commands come from the rules; the dice of this copy are never rolled.
    const Game game(state, []() { return 1; });
    const std::vector<Command> legal = game.legalCommands();
    if (legal.empty()) {
        return Pass{};
    }
    if (legal.size() == 1) {
        return legal.front();
    }
    switch (state.phase) {
    case Phase::Roll:           return chooseRoll(state);
    case Phase::RerollDecision: return chooseReroll(state);
    case Phase::BusinessSwap:   return chooseSwap(state, legal);
    case Phase::Build:          return chooseBuild(state, legal);
    case Phase::GameOver:       break;
    }
    return legal.front();
}

Command Bot::chooseRoll(const GameState& state)
{
    return RollDice{ Analysis(state).bestDice(state.activePlayer) };
}

Command Bot::chooseReroll(const GameState& state)
{
    const int me = state.activePlayer;
    const Analysis analysis(state);
    double keep = keepIncome(state)[me];
    if (state.rolledDouble() && state.active().has(CardId::AmusementPark)) {
        keep += analysis.freshRoll(me); // the extra turn
    }
    return analysis.freshRoll(me) > keep ? Command{ Reroll{} } : Command{ KeepRoll{} };
}

Command Bot::chooseSwap(const GameState& state, const std::vector<Command>& legal)
{
    const int me = state.activePlayer;
    std::vector<Option> options;
    for (const Command& command : legal) {
        if (const SwapCards* swap = std::get_if<SwapCards>(&command)) {
            GameState next = state;
            --next.players[me].cards[index(swap->give)];
            ++next.players[swap->opponent].cards[index(swap->give)];
            --next.players[swap->opponent].cards[index(swap->take)];
            ++next.players[me].cards[index(swap->take)];
            options.push_back({ command, score(next, me, m_settings) });
        } else {
            options.push_back({ command, score(state, me, m_settings) });
        }
    }
    return pick(options);
}

Command Bot::chooseBuild(const GameState& state, const std::vector<Command>& legal)
{
    const int me = state.activePlayer;
    std::vector<Option> options;
    for (const Command& command : legal) {
        GameState next = state;
        if (const Buy* buy = std::get_if<Buy>(&command)) {
            next = withCard(state, me, buy->card);
            if (hasAllLandmarks(next.players[me])) {
                return command; // the last landmark wins
            }
        }
        options.push_back({ command, score(next, me, m_settings) });
    }
    return m_settings.rollouts > 0 ? pickByRollouts(state, std::move(options)) : pick(options);
}

Command Bot::pick(const std::vector<Option>& options)
{
    double best = std::numeric_limits<double>::infinity();
    for (const Option& option : options) {
        best = std::min(best, option.score);
    }
    const double limit = best + std::max(m_settings.tolerance * std::abs(best), 1e-9);

    std::vector<const Option*> good;
    for (const Option& option : options) {
        if (option.score <= limit) {
            good.push_back(&option);
        }
    }
    return good[m_random() % good.size()]->command;
}

Command Bot::pickByRollouts(const GameState& state, std::vector<Option> options)
{
    std::stable_sort(options.begin(), options.end(), [](const Option& a, const Option& b) {
        return a.score < b.score;
    });
    if (int(options.size()) > m_settings.candidates) {
        options.resize(std::max(m_settings.candidates, 1));
    }
    if (options.size() == 1) {
        return options.front().command;
    }

    // Every choice meets the same dice and the same opponents' whims, so the
    // difference in wins comes from the choice, not from luck.
    std::vector<std::uint64_t> seeds(m_settings.rollouts);
    for (std::uint64_t& seed : seeds) {
        seed = m_random();
    }

    const int me = state.activePlayer;
    const BotSettings policy = botSettings(BotLevel::Normal);
    int bestWins = -1;
    std::size_t best = 0;
    for (std::size_t i = 0; i < options.size(); ++i) {
        int wins = 0;
        for (std::uint64_t seed : seeds) {
            Game game(state, randomDice(seed));
            game.apply(options[i].command);
            Bot player(policy, seed ^ 0x9E3779B97F4A7C15ull);
            for (int step = 0; step < kRolloutSteps && game.state().phase != Phase::GameOver; ++step) {
                game.apply(player.choose(game.state()));
            }
            wins += game.state().winner == me ? 1 : 0;
        }
        // On a tie the estimate decides: options are sorted by it.
        if (wins > bestWins) {
            bestWins = wins;
            best = i;
        }
    }
    return options[best].command;
}

} // namespace cbcg
