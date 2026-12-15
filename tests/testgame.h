#ifndef TESTGAME_H
#define TESTGAME_H

#include "carddataconfigreader.h"
#include "logic/gamelogic.h"
#include "logic/player.h"

#include <deque>
#include <initializer_list>
#include <memory>

/// A game wired the same way as GameApplication, minus the UI and the network:
/// card data comes from CardsDataConfig.ini and the dice come from a queue.
class TestGame
{
public:
    explicit TestGame(int playerCount);

    GameLogic& logic();

    std::shared_ptr<Player> player(int playerId);

    /// A fresh card instance read from the INI.
    std::shared_ptr<Card> newCard(CardId cardId);

    void give(int playerId, CardId cardId, int count = 1);

    void takeAway(int playerId, CardId cardId);

    void setCoins(int playerId, int coins);

    int coins(int playerId);

    /// Rolls as many dice as values are given; each die shows the given value.
    void roll(std::initializer_list<int> dice);

    void buy(CardId cardId);

    void skip();

private:
    CardDataConfigReader m_reader;
    GameLogic m_logic;
    std::deque<int> m_dice;
};

/// Runs the Qt event loop, so timers started by the logic can fire.
void pumpEvents(int milliseconds);

#endif // TESTGAME_H
