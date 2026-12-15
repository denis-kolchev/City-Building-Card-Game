#pragma once

#include <cbcg/game.h>

#include <catch2/catch_test_macros.hpp>

#include <deque>
#include <memory>
#include <vector>

namespace cbcg::test {

/// Dice that show the given values in order.
inline DieSource dice(std::vector<int> values)
{
    auto queue = std::make_shared<std::deque<int>>(values.begin(), values.end());
    return [queue]() {
        REQUIRE_FALSE(queue->empty());
        const int value = queue->front();
        queue->pop_front();
        return value;
    };
}

inline void give(GameState& state, int player, CardId card, int count = 1)
{
    state.players[player].cards[index(card)] += count;
}

inline void takeAway(GameState& state, int player, CardId card)
{
    REQUIRE(state.players[player].cards[index(card)] > 0);
    --state.players[player].cards[index(card)];
}

inline void setCoins(GameState& state, std::vector<int> coins)
{
    REQUIRE(coins.size() == state.players.size());
    for (std::size_t i = 0; i < coins.size(); ++i) {
        state.players[i].coins = coins[i];
    }
}

inline int coins(const Game& game, int player)
{
    return game.state().players[player].coins;
}

inline bool isRejected(const std::vector<Event>& events)
{
    return events.size() == 1 && std::holds_alternative<CommandRejected>(events.front());
}

inline std::optional<RejectReason> rejection(const std::vector<Event>& events)
{
    if (!isRejected(events)) {
        return std::nullopt;
    }
    return std::get<CommandRejected>(events.front()).reason;
}

/// Applies a command that must be accepted.
inline std::vector<Event> play(Game& game, const Command& command)
{
    auto events = game.apply(command);
    REQUIRE_FALSE(isRejected(events));
    return events;
}

template <class E>
std::vector<E> eventsOf(const std::vector<Event>& events)
{
    std::vector<E> result;
    for (const Event& event : events) {
        if (const E* e = std::get_if<E>(&event)) {
            result.push_back(*e);
        }
    }
    return result;
}

} // namespace cbcg::test
