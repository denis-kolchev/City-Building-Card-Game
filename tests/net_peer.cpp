// A Qt player without a window, to play a network game with another app:
// the Mac app checks with it that both speak the same lines.
//
//   cbcg_net_peer --host <port>              Qt hosts: its person and a network seat;
//                                            the finders see the table as "Qt"
//   cbcg_net_peer --join <address> <port>    Qt joins as "Qt"
//   cbcg_net_peer --join-found               Qt finds a table on this computer and joins it
//
// The Qt person plays as a Normal bot would. The peer prints the winner and
// the state hash at the end and exits with 0; with 1 when the game does not
// end in time, with 2 when the turns did not fit and needed the host's state.

#include "logic/gamesession.h"
#include "net/landiscovery.h"
#include "net/networkclient.h"
#include "net/networkhost.h"

#include <cbcg/bot.h>
#include <cbcg/protocol.h>

#include <QCoreApplication>
#include <QTextStream>
#include <QTimer>

#include <cstdio>
#include <variant>

namespace {

template <class... Ts>
struct Overloaded : Ts... {
    using Ts::operator()...;
};

void play(GameSession& session, const cbcg::Command& command)
{
    std::visit(Overloaded{
        [&](const cbcg::RollDice& c) { session.rollDice(c.count); },
        [&](const cbcg::KeepRoll&) { session.keepRoll(); },
        [&](const cbcg::Reroll&) { session.reroll(); },
        [&](const cbcg::Buy& c) { session.buy(c.card); },
        [&](const cbcg::Pass&) { session.pass(); },
        [&](const cbcg::SwapCards& c) { session.swap({ c.opponent, c.give, c.take }); },
        [&](const cbcg::DeclineSwap&) { session.declineSwap(); },
    }, command);
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments();
    const bool hosting = args.value(1) == QLatin1String("--host");
    const bool joinFound = args.value(1) == QLatin1String("--join-found");
    const bool joining = args.value(1) == QLatin1String("--join") || joinFound;
    if (!(hosting && args.size() == 3) && !(joining && args.size() == (joinFound ? 2 : 4))) {
        std::fprintf(stderr, "usage: cbcg_net_peer --host <port> | --join <address> <port> | --join-found\n");
        return 64;
    }
    QString address = args.value(2);
    quint16 port = quint16(args.value(3).toUInt());

    GameSession session;
    session.setBotDelay(0);
    NetworkHost host(&session);
    NetworkClient client(&session);
    int desyncs = 0;
    QObject::connect(&session, &GameSession::desynced, [&]() { ++desyncs; });

    QTextStream out(stdout);
    auto finish = [&](int code) {
        if (session.isPlaying()) {
            out << (hosting ? "Qt host" : "Qt client") << ": winner " << session.winner().value_or(-1) << " hash "
                << QString::number(cbcg::protocol::stateHash(session.state()), 16) << " resyncs " << desyncs << Qt::endl;
        }
        QCoreApplication::exit(code);
    };

    if (hosting) {
        const QVector<GameSession::Seat> seats{ { QStringLiteral("Qt"), std::nullopt, false },
                                                { QString(), std::nullopt, true },
                                                { QString(), cbcg::BotLevel::Easy, false } };
        if (!host.open(seats, quint16(args[2].toUInt()))) {
            std::fprintf(stderr, "cannot open: %s\n", qPrintable(host.errorString()));
            return 1;
        }
        auto *beacon = new LanBeacon(&host, &app);
        beacon->setName(QStringLiteral("Qt"));
        beacon->listen();
        QObject::connect(&host, &NetworkHost::lobbyChanged, [&]() {
            if (host.canStart() && !host.isStarted()) {
                out << "Qt host: " << host.lobby()[1].name << " joined" << Qt::endl;
                host.start();
            }
        });
    } else {
        // The host may not be up yet: try again until it is.
        client.setRetry(500, 60);
        QObject::connect(&client, &NetworkClient::statusChanged, [&]() {
            if (client.status() == NetworkClient::Status::Closed && !session.isPlaying()) {
                QTimer::singleShot(500, &client, [&]() { client.join(address, port, QStringLiteral("Qt")); });
            } else if (client.status() == NetworkClient::Status::Closed && session.phase() != cbcg::Phase::GameOver) {
                std::fprintf(stderr, "%s\n", qPrintable(client.message()));
                finish(1);
            }
        });
        if (joinFound) {
            auto *finder = new LanFinder(&app);
            finder->setTargets({ QHostAddress(QHostAddress::LocalHost) });
            finder->setTiming(200, 2000);
            QObject::connect(finder, &LanFinder::tablesChanged, [&, finder]() {
                for (const landiscovery::Table& table : finder->tables()) {
                    if (table.joinable() && port == 0) {
                        address = table.address.toString();
                        port = table.port;
                        out << "Qt client: found " << table.name << " at " << address << ":" << port << Qt::endl;
                        finder->stop();
                        client.join(address, port, QStringLiteral("Qt"));
                        return;
                    }
                }
            });
            finder->start();
        } else {
            client.join(address, port, QStringLiteral("Qt"));
        }
    }

    // The Qt person plays as a Normal bot; a client waits for each command to come back.
    cbcg::Bot bot(cbcg::BotLevel::Normal, 7);
    std::uint64_t actedOn = 0;
    QTimer step;
    QObject::connect(&step, &QTimer::timeout, [&]() {
        if (!session.isPlaying()) {
            return;
        }
        if (session.phase() == cbcg::Phase::GameOver) {
            step.stop();
            // The last turns reach the other side first.
            QTimer::singleShot(hosting ? 2000 : 200, [&]() { finish(desyncs == 0 ? 0 : 2); });
            return;
        }
        const std::uint64_t hash = cbcg::protocol::stateHash(session.state());
        if (session.isHumanTurn() && hash != actedOn) {
            actedOn = hash;
            play(session, bot.choose(session.state()));
        }
    });
    step.start(5);

    QTimer::singleShot(180000, [&]() {
        std::fprintf(stderr, "the game does not end\n");
        finish(1);
    });
    return app.exec();
}
