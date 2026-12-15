#pragma once

// What players at different computers send each other, as text: commands,
// whole states and turns. Plain C++20, no Qt and no network: the apps carry
// these lines over their own connections.
//
// One computer, the host, keeps the game. It checks each command, applies it,
// and sends every player a Turn: the command and the dice it threw. The others
// replay the turn on their copy of the game with those dice, so they never
// learn the dice to come:
//
//     // host
//     const int player = game.state().activePlayer;
//     const auto events = game.apply(command);
//     send(cbcg::protocol::encode(cbcg::protocol::makeTurn(player, command, events, game.state())));
//
//     // everyone else: the game's dice come from `queue`
//     cbcg::protocol::DiceQueue queue;
//     cbcg::Game game(*cbcg::protocol::decodeState(startLine), queue.source());
//     ...
//     const auto turn = cbcg::protocol::decodeTurn(line);
//     if (!turn || !cbcg::protocol::replay(game, queue, *turn)) { /* ask for the state */ }
//
// Every text is one line of tokens separated by single spaces. The decoders
// accept only what the encoders write and return nothing for anything else.

#include "game.h"

#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cbcg::protocol {

/// Grows whenever a text below changes meaning; players with different
/// versions must not play together.
inline constexpr int kVersion = 1;

// -------------------------------------------------------------- commands ---

/// "roll 2", "keep", "reroll", "buy 6", "pass", "swap 1 4 12", "decline".
/// Cards are CardId values.
std::string encode(const Command& command);
std::optional<Command> decodeCommand(std::string_view text);

/// Dice the command throws when the game accepts it.
int diceThrownBy(const Command& command);

// ----------------------------------------------------------------- state ---

/// The whole state, to start a game or to catch up after a lost connection:
/// players, active player, phase, dice, reroll used, winner (-1 for none),
/// the market, then the coins and cards of each player.
std::string encode(const GameState& state);
std::optional<GameState> decodeState(std::string_view text);

/// Equal states have equal hashes on every platform. A player whose hash
/// differs from the host's has lost track of the game.
std::uint64_t stateHash(const GameState& state);

// ------------------------------------------------------------------ turn ---

/// One command the host accepted.
struct Turn {
    int player = 0;          // who sent it: the active player
    Command command;
    std::vector<int> dice;   // the dice it threw, in order
    std::uint64_t hash = 0;  // stateHash() after it

    bool operator==(const Turn&) const = default;
};

/// "<player> <hash, 16 hex digits> <die count> <dice...> <command>".
std::string encode(const Turn& turn);
/// Also checks that the dice fit the command: as many as it throws, 1 to 6.
std::optional<Turn> decodeTurn(std::string_view text);

/// The dice of the DiceRolled events.
std::vector<int> diceThrown(const std::vector<Event>& events);

/// The turn for a command the host has just applied.
Turn makeTurn(int player, const Command& command, const std::vector<Event>& events,
              const GameState& after);

// ---------------------------------------------------------------- replay ---

/// Dice that come from the host: each turn's dice are pushed before the game
/// throws them. Copies share the queue.
class DiceQueue {
public:
    DiceQueue();

    void push(const std::vector<int>& dice);
    void clear();
    std::size_t size() const;

    /// For the game. Throws std::logic_error when the game needs a die the
    /// host did not send.
    DieSource source() const;

private:
    std::shared_ptr<std::deque<int>> m_dice;
};

/// Plays a turn from the host on a game whose dice come from `queue`. Returns
/// the events, or nothing when the game no longer matches the host's: wrong
/// player, a rejected command, unused dice or another hash. Then the game
/// must be replaced by the host's state.
std::optional<std::vector<Event>> replay(Game& game, DiceQueue& queue, const Turn& turn);

} // namespace cbcg::protocol
