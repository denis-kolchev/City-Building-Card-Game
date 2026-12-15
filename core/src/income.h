#pragma once

// Income, shared by the game and the bots. Not part of the public interface.

#include "cbcg/game.h"

#include <vector>

namespace cbcg::detail {

/// Pays everyone for the state's dice, in activation order: red, green, blue,
/// then the Stadium and the TV Center. Changes only coins; adds one event per
/// payment when `events` is given. The Business Center is left to the game.
void payIncome(GameState& state, std::vector<Event>* events);

} // namespace cbcg::detail
