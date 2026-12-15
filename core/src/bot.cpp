#include "cbcg/bot.h"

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

std::vector<int> coinChanges(const GameState& before, const GameState& after)
{
    std::vector<int> changes(before.players.size());
    for (std::size_t i = 0; i < changes.size(); ++i) {
        changes[i] = after.players[i].coins - before.players[i].coins;
    }
    return changes;
}

/// How everyone's coins change when `active` rolls `total`: the rules
/// themselves play the roll on a copy of the state.
std::vector<int> rollIncome(const GameState& state, int active, int total)
{
    GameState copy = state;
    copy.activePlayer = active;
    copy.phase = Phase::Roll;
    copy.rerollUsed = true; // no Radio Tower: this roll is final
    copy.dice = {};
    copy.winner.reset();

    const bool twoDice = total > 6;
    if (twoDice) {
        // Lets the rules take two dice; the station itself pays nothing.
        copy.players[active].cards[index(CardId::RailwayStation)] = 1;
    }
    const int first = twoDice ? 6 : total;
    const int second = twoDice ? total - 6 : 0;
    int rolled = 0;
    Game game(std::move(copy), [&rolled, first, second]() { return rolled++ == 0 ? first : second; });
    game.apply(RollDice{ twoDice ? 2 : 1 });
    return coinChanges(state, game.state());
}

/// How everyone's coins change if the active player keeps the roll.
std::vector<int> keepIncome(const GameState& state)
{
    Game game(state, []() { return 1; });
    game.apply(KeepRoll{});
    return coinChanges(state, game.state());
}

GameState withCard(GameState state, int player, CardId card, bool pay = true)
{
    PlayerState& owner = state.players[player];
    if (pay) {
        owner.coins -= cardInfo(card).price;
    }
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
        , m_gains(m_playerCount)
        , m_dice(m_playerCount, 1)
    {
        for (int roller = 0; roller < m_playerCount; ++roller) {
            for (int total = 1; total <= kMaxTotal; ++total) {
                m_gains[roller][total] = rollIncome(state, roller, total);
            }
        }
        for (int player = 0; player < m_playerCount; ++player) {
            m_dice[player] = bestDice(player);
        }
    }

    /// What `who` gets when `roller` rolls `total`.
    int gain(int roller, int total, int who) const { return m_gains[roller][total][who]; }

    /// The roller's expected coins from rolling `count` dice; each coin an
    /// opponent gets counts `opponentWeight` against.
    double rollValue(int roller, int count, double opponentWeight = 0) const
    {
        double value = 0;
        for (int total = 1; total <= kMaxTotal; ++total) {
            const double p = chance(count, total);
            if (p > 0) {
                value += p * outcomeValue(m_gains[roller][total], roller, opponentWeight);
            }
        }
        if (count == 2 && has(roller, CardId::AmusementPark)) {
            value *= kAmusementParkTurns;
        }
        return value;
    }

    double outcomeValue(const std::vector<int>& gains, int player, double opponentWeight) const
    {
        if (opponentWeight == 0 || m_playerCount < 2) {
            return gains[player];
        }
        double others = 0;
        for (int other = 0; other < m_playerCount; ++other) {
            if (other != player) {
                others += gains[other];
            }
        }
        return gains[player] - opponentWeight * others / (m_playerCount - 1);
    }

    int bestDice(int player, double opponentWeight = 0) const
    {
        if (!has(player, CardId::RailwayStation)) {
            return 1;
        }
        return rollValue(player, 2, opponentWeight) > rollValue(player, 1, opponentWeight) ? 2 : 1;
    }

    /// The best roll value with no Radio Tower left.
    double freshRoll(int player, double opponentWeight = 0) const
    {
        return rollValue(player, bestDice(player, opponentWeight), opponentWeight);
    }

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
    /// for each. `extraCost` is spent on top: a card planned for later.
    double roundsToWin(int player, double roundsPerLandmark, int extraCost = 0) const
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
        const double gap = std::max(0, cost + extraCost - state.coins);
        return gap / std::max(incomePerRound(player), kMinIncome) + roundsPerLandmark * missing;
    }

    int playerCount() const { return m_playerCount; }

private:
    bool has(int player, CardId card) const { return m_state.players[player].has(card); }

    const GameState& m_state;
    int m_playerCount;
    std::vector<std::array<std::vector<int>, kMaxTotal + 1>> m_gains; // [roller][total][player]
    std::vector<int> m_dice;                                           // the dice each player rolls
};

/// How good the state is for `player`; lower is better. The bot's own rounds
/// to win, less a share of the leading opponent's.
double score(const GameState& state, int player, const BotSettings& settings, int extraCost = 0)
{
    const Analysis analysis(state);
    double value = analysis.roundsToWin(player, settings.roundsPerLandmark, extraCost);
    if (settings.opponentWeight > 0 && analysis.playerCount() > 1) {
        double leader = std::numeric_limits<double>::infinity();
        for (int other = 0; other < analysis.playerCount(); ++other) {
            if (other != player) {
                leader = std::min(leader, analysis.roundsToWin(other, settings.roundsPerLandmark));
            }
        }
        value -= settings.opponentWeight * leader;
    }
    return value;
}

/// The score with the best establishment to buy next turn, if one helps.
double scoreWithNextCard(const GameState& state, int player, const BotSettings& settings)
{
    double best = score(state, player, settings);
    const PlayerState& owner = state.players[player];
    for (const CardInfo& info : kCards) {
        if (isLandmark(info.id) || state.supply[index(info.id)] == 0 || (isMajor(info.id) && owner.has(info.id))) {
            continue;
        }
        // Not paid now: the price is counted as coins still to earn.
        const GameState next = withCard(state, player, info.id, false);
        best = std::min(best, score(next, player, settings, info.price));
    }
    return best;
}

} // namespace

BotSettings botSettings(BotLevel level)
{
    switch (level) {
    case BotLevel::Easy:
        return BotSettings{ .habits = true };
    case BotLevel::Normal:
        return BotSettings{ .roundsPerLandmark = 0.5, .opponentWeight = 0, .lookAhead = false, .tolerance = 0.03 };
    case BotLevel::Hard:
        return BotSettings{ .roundsPerLandmark = 0.5, .opponentWeight = 0.3, .lookAhead = true, .tolerance = 0 };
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
    if (m_settings.habits) {
        return chooseByHabit(state, legal);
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

Command Bot::chooseByHabit(const GameState& state, const std::vector<Command>& legal)
{
    const PlayerState& me = state.active();
    switch (state.phase) {
    case Phase::Roll:
        // Two dice now and then, once there is a station.
        return RollDice{ me.has(CardId::RailwayStation) && randomChance(0.5) ? 2 : 1 };
    case Phase::RerollDecision:
        // Rolls again only when the roll brings nothing.
        return keepIncome(state)[state.activePlayer] > 0 ? Command{ KeepRoll{} } : Command{ Reroll{} };
    case Phase::BusinessSwap:
        return DeclineSwap{};
    case Phase::Build: {
        std::vector<CardId> landmarks;
        std::vector<CardId> establishments;
        for (const Command& command : legal) {
            if (const Buy* buy = std::get_if<Buy>(&command)) {
                (isLandmark(buy->card) ? landmarks : establishments).push_back(buy->card);
            }
        }
        // The cheapest landmark, usually; then a random establishment, often.
        if (!landmarks.empty() && randomChance(0.8)) {
            return Buy{ landmarks.front() }; // kCards lists landmarks cheapest first
        }
        if (!establishments.empty() && randomChance(0.7)) {
            return Buy{ establishments[m_random() % establishments.size()] };
        }
        return Pass{};
    }
    case Phase::GameOver:
        break;
    }
    return legal.front();
}

Command Bot::chooseRoll(const GameState& state)
{
    const Analysis analysis(state);
    return RollDice{ analysis.bestDice(state.activePlayer, m_settings.opponentWeight) };
}

Command Bot::chooseReroll(const GameState& state)
{
    const int me = state.activePlayer;
    const Analysis analysis(state);
    double keep = analysis.outcomeValue(keepIncome(state), me, m_settings.opponentWeight);
    if (state.rolledDouble() && state.active().has(CardId::AmusementPark)) {
        keep += analysis.freshRoll(me, m_settings.opponentWeight); // the extra turn
    }
    return analysis.freshRoll(me, m_settings.opponentWeight) > keep ? Command{ Reroll{} } : Command{ KeepRoll{} };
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
        const double value = m_settings.lookAhead ? scoreWithNextCard(next, me, m_settings)
                                                  : score(next, me, m_settings);
        options.push_back({ command, value });
    }
    return pick(options);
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

bool Bot::randomChance(double probability)
{
    // Integers only, so a seed gives the same bot on every platform.
    return double(m_random() % 1'000'000) < probability * 1'000'000;
}

} // namespace cbcg
