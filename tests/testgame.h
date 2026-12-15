#ifndef TESTGAME_H
#define TESTGAME_H

#include "carddataconfigreader.h"
#include "logic/gamelogic.h"

#include <deque>
#include <initializer_list>
#include <memory>

/// GameLogic with the card texts from the INI, known dice and a log of
/// every signal it sends, as "signalName arg arg".
class TestGame
{
public:
    explicit TestGame(int playerCount);

    explicit TestGame(cbcg::GameState state);

    GameLogic& logic();

    const cbcg::GameState& state();

    void queueDice(std::initializer_list<int> dice);

    /// Rolls as many dice as values are given.
    void roll(std::initializer_list<int> dice);

    /// The signals sent since the last call.
    QStringList takeLog();

private:
    void record(const QString& entry);

    CardDataConfigReader m_reader;
    GameLogic m_logic;
    std::shared_ptr<std::deque<int>> m_dice = std::make_shared<std::deque<int>>();
    QStringList m_log;
};

#endif // TESTGAME_H
