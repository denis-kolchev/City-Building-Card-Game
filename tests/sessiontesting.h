#pragma once

// Helpers for tests of GameSession and the network: the event loop, random
// players and the seats as each computer sees them.

#include "logic/gamesession.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>

#include <random>
#include <variant>

namespace sessiontest {

template <class... Ts>
struct Overloaded : Ts... {
    using Ts::operator()...;
};
template <class... Ts>
Overloaded(Ts...) -> Overloaded<Ts...>;

/// Runs the event loop until done() or the time is up; returns done().
template <class Done>
bool waitFor(Done done, int milliseconds = 10000)
{
    QElapsedTimer timer;
    timer.start();
    while (!done()) {
        if (timer.elapsed() > milliseconds) {
            return done();
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
        QThread::usleep(200);
    }
    return true;
}

/// The command as a person gives it, through the session's own methods.
inline void act(GameSession& session, const cbcg::Command& command)
{
    std::visit(Overloaded{
        [&](const cbcg::RollDice& roll) { session.rollDice(roll.count); },
        [&](const cbcg::KeepRoll&) { session.keepRoll(); },
        [&](const cbcg::Reroll&) { session.reroll(); },
        [&](const cbcg::Buy& buy) { session.buy(buy.card); },
        [&](const cbcg::Pass&) { session.pass(); },
        [&](const cbcg::SwapCards& swap) { session.swap({ swap.opponent, swap.give, swap.take }); },
        [&](const cbcg::DeclineSwap&) { session.declineSwap(); },
    }, command);
}

/// A random legal command for the active player of the session's game.
inline cbcg::Command randomCommand(const GameSession& session, std::mt19937_64& random)
{
    const cbcg::Game probe(session.state(), cbcg::randomDice(0));
    const auto legal = probe.legalCommands();
    return legal[random() % legal.size()];
}

/// The host's seats as the computer of seat `me` sees them: every other
/// person is remote, and its own is not.
inline QVector<GameSession::Seat> seatsFor(QVector<GameSession::Seat> seats, int me)
{
    for (int index = 0; index < seats.size(); ++index) {
        if (!seats[index].bot) {
            seats[index].remote = index != me;
        }
    }
    return seats;
}

inline QStringList logTexts(const GameSession& session)
{
    QStringList texts;
    for (const auto& entry : session.log()) {
        texts << entry.text;
    }
    return texts;
}

inline quint64 hash(const GameSession& session)
{
    return cbcg::protocol::stateHash(session.state());
}

} // namespace sessiontest
