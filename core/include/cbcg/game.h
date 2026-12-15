#pragma once

// The game rules without any UI or Qt: commands go in, events come out.
//
//     cbcg::Game game(3, seed);
//     for (const cbcg::Event& event : game.apply(cbcg::RollDice{1})) { ... }
//
// apply() checks every command against the current phase and the rules; a
// command that breaks them changes nothing and returns CommandRejected.

#include "cards.h"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <variant>
#include <vector>

namespace cbcg {

inline constexpr int kMinPlayers = 2;
inline constexpr int kMaxPlayers = 5;
inline constexpr int kStartingCoins = 3;

// ----------------------------------------------------------------- state ---

enum class Phase : std::uint8_t {
    Roll,           // the active player rolls 1 or 2 dice
    RerollDecision, // Radio Tower: keep the roll or roll again
    BusinessSwap,   // Business Center: swap establishments or decline
    Build,          // buy one card or pass
    GameOver,
};

struct PlayerState {
    int coins = kStartingCoins;
    std::array<int, kCardCount> cards{}; // copies of each card; landmarks are 0 or 1

    int count(CardId id) const { return cards[index(id)]; }
    bool has(CardId id) const { return count(id) > 0; }
};

struct GameState {
    std::vector<PlayerState> players;
    std::array<int, kCardCount> supply{}; // cards left in the market; 0 for landmarks
    int activePlayer = 0;
    Phase phase = Phase::Roll;
    std::array<int, 2> dice{}; // the last roll; dice[1] is 0 after a one-die roll
    bool rerollUsed = false;   // Radio Tower is once per turn
    std::optional<int> winner;

    int diceTotal() const { return dice[0] + dice[1]; }
    bool rolledDouble() const { return dice[1] != 0 && dice[0] == dice[1]; }
    const PlayerState& active() const { return players[activePlayer]; }
};

// -------------------------------------------------------------- commands ---

struct RollDice { int count = 1; bool operator==(const RollDice&) const = default; };
struct KeepRoll { bool operator==(const KeepRoll&) const = default; };
struct Reroll { bool operator==(const Reroll&) const = default; };
struct Buy { CardId card = CardId::None; bool operator==(const Buy&) const = default; };
struct Pass { bool operator==(const Pass&) const = default; };
/// Business Center: give one of your establishments for one of the opponent's.
struct SwapCards { int opponent = -1; CardId give = CardId::None; CardId take = CardId::None; bool operator==(const SwapCards&) const = default; };
struct DeclineSwap { bool operator==(const DeclineSwap&) const = default; };

using Command = std::variant<RollDice, KeepRoll, Reroll, Buy, Pass, SwapCards, DeclineSwap>;

// ---------------------------------------------------------------- events ---

struct DiceRolled { int player; int die1; int die2; bool operator==(const DiceRolled&) const = default; };
struct RerollOffered { int player; bool operator==(const RerollOffered&) const = default; };
/// Coins from the bank.
struct CoinsEarned { int player; int amount; CardId source; bool operator==(const CoinsEarned&) const = default; };
/// Coins from one player to another. amount can be smaller than owed, even 0.
struct CoinsPaid { int from; int to; int amount; CardId source; bool operator==(const CoinsPaid&) const = default; };
struct SwapOffered { int player; bool operator==(const SwapOffered&) const = default; };
struct CardsSwapped { int player; int opponent; CardId given; CardId taken; bool operator==(const CardsSwapped&) const = default; };
struct CardBought { int player; CardId card; int price; bool operator==(const CardBought&) const = default; };
/// Income is collected; the active player may build now.
struct BuildStarted { int player; bool operator==(const BuildStarted&) const = default; };
struct TurnStarted { int player; bool extraTurn; bool operator==(const TurnStarted&) const = default; };
struct GameWon { int player; bool operator==(const GameWon&) const = default; };

enum class RejectReason : std::uint8_t {
    WrongPhase,
    GameOver,
    InvalidDiceCount,  // not 1 or 2
    NeedsRailwayStation,
    UnknownCard,
    SoldOut,
    AlreadyOwned,      // landmarks and purple cards: one per player
    NotEnoughCoins,
    InvalidSwap,
};

struct CommandRejected { RejectReason reason; bool operator==(const CommandRejected&) const = default; };

using Event = std::variant<DiceRolled, RerollOffered, CoinsEarned, CoinsPaid, SwapOffered,
                           CardsSwapped, CardBought, BuildStarted, TurnStarted, GameWon,
                           CommandRejected>;

std::string_view toString(RejectReason reason);

// ------------------------------------------------------------------ game ---

/// Returns one die, 1..6.
using DieSource = std::function<int()>;

/// Random dice from a seed. The same seed gives the same dice on every
/// platform; a copy continues independently from the same point.
DieSource randomDice(std::uint64_t seed);

class Game {
public:
    /// A new game; the dice come from a generator seeded with `seed`, so the
    /// same seed and the same commands always give the same game.
    Game(int playerCount, std::uint64_t seed);

    /// Continues from any state with the given dice; for tests and replays.
    Game(GameState state, DieSource dieSource);

    /// The state before the first turn: 3 coins, a Wheat Field and a Bakery
    /// for everyone, 6 copies of each establishment and one purple card of
    /// each kind per player in the market.
    static GameState initialState(int playerCount);

    std::vector<Event> apply(const Command& command);

    /// Every command apply() accepts now.
    std::vector<Command> legalCommands() const;

    const GameState& state() const { return m_state; }

private:
    void roll(const RollDice& command, std::vector<Event>& events);
    void collectIncome(std::vector<Event>& events);
    void finishIncome(std::vector<Event>& events);
    void buy(CardId card, std::vector<Event>& events);
    void endTurn(std::vector<Event>& events);
    std::optional<RejectReason> checkBuy(CardId card) const;
    std::optional<RejectReason> checkSwap(const SwapCards& swap) const;
    bool legalSwapExists() const;

    int rollDie();

    GameState m_state;
    DieSource m_dieSource;
};

} // namespace cbcg
