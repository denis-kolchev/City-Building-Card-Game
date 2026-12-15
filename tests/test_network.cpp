// The network game over real connections on this computer.

#include "sessiontesting.h"

#include "net/netconnection.h"
#include "net/networkclient.h"
#include "net/networkhost.h"

#include <catch2/catch_test_macros.hpp>

#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>

#include <memory>

using namespace sessiontest;
using Seat = GameSession::Seat;
using Status = NetworkClient::Status;
using cbcg::BotLevel;

namespace {

Seat here(const QString& name) { return { name, std::nullopt, false }; }
Seat remote() { return { QString(), std::nullopt, true }; }
Seat bot(BotLevel level) { return { QString(), level, false }; }

struct Player {
    std::unique_ptr<GameSession> session = std::make_unique<GameSession>();
    std::unique_ptr<NetworkClient> client = std::make_unique<NetworkClient>(session.get());
};

/// A host with its seats, and the players who join it.
struct NetTable {
    GameSession hostSession;
    NetworkHost host{ &hostSession };
    std::vector<std::unique_ptr<Player>> players;
    int turns = 0;

    explicit NetTable(const QVector<Seat>& seats)
    {
        hostSession.setBotDelay(0);
        QObject::connect(&hostSession, &GameSession::turnPlayed, [this]() { ++turns; });
        REQUIRE(host.open(seats, 0));
        REQUIRE(host.port() != 0);
    }

    Player& join(const QString& name)
    {
        players.push_back(std::make_unique<Player>());
        Player& player = *players.back();
        player.client->setRetry(50, 40);
        player.client->join(QStringLiteral("127.0.0.1"), host.port(), name);
        return player;
    }

    Player* at(int seat)
    {
        for (auto& player : players) {
            if (player->client->seat() == seat) {
                return player.get();
            }
        }
        return nullptr;
    }

    bool inStep() const
    {
        for (const auto& player : players) {
            if (player->client->status() != Status::Playing || hash(*player->session) != hash(hostSession)) {
                return false;
            }
        }
        return true;
    }

    bool over() const { return hostSession.phase() == cbcg::Phase::GameOver; }

    void step(std::mt19937_64& random)
    {
        const int before = turns;
        const int active = hostSession.activePlayer();
        const auto& player = hostSession.players()[active];
        int expected = 1;
        if (player.isBot()) {
            // The bot plays at the host by itself.
        } else {
            GameSession& session = player.isRemote() ? *at(active)->session : hostSession;
            const cbcg::Command command = randomCommand(session, random);
            expected = std::holds_alternative<cbcg::Reroll>(command) ? 2 : 1;
            act(session, command);
        }
        REQUIRE(waitFor([&]() { return turns >= before + expected && inStep(); }));
    }
};

} // namespace

// ------------------------------------------------------------- messages ---

TEST_CASE("Seats and names survive the trip", "[network]")
{
    const QVector<Seat> seats{ here("Анна Ли"), bot(BotLevel::Hard), remote(), here("-"), here("a%20b") };
    const auto words = netmsg::words("x " + netmsg::encodeSeats(seats) + " tail");
    qsizetype at = 1;
    const auto decoded = netmsg::decodeSeats(words, at);
    REQUIRE(decoded);
    CHECK(words[at] == "tail");
    REQUIRE(decoded->size() == seats.size());
    for (int index = 0; index < seats.size(); ++index) {
        CHECK((*decoded)[index].name == seats[index].name);
        CHECK((*decoded)[index].bot == seats[index].bot);
        CHECK((*decoded)[index].remote == !seats[index].bot); // every person, until markOwnSeat()
    }
    const auto mine = netmsg::markOwnSeat(*decoded, 3);
    CHECK_FALSE(mine[3].remote);
    CHECK(mine[0].remote);

    const QVector<netmsg::LobbySeat> lobby{ { "Ann", std::nullopt, false }, { {}, std::nullopt, true },
                                            { "Easy", BotLevel::Easy, false } };
    at = 0;
    const auto lobbyWords = netmsg::words(netmsg::encodeLobby(lobby));
    CHECK(netmsg::decodeLobby(lobbyWords, at) == lobby);

    for (const char* bad : { "", "1 p a", "6 p a p b p c p d p e p f", "2 p a", "2 p a x b", "2 p a b3 b" }) {
        CAPTURE(bad);
        qsizetype from = 0;
        CHECK_FALSE(netmsg::decodeSeats(netmsg::words(bad), from));
    }
}

// ---------------------------------------------------------------- lobby ---

TEST_CASE("People take the open seats, and the game starts when all are taken", "[network]")
{
    NetTable table({ here("Ann"), remote(), bot(BotLevel::Easy), remote() });
    CHECK_FALSE(table.host.canStart());
    CHECK_FALSE(table.host.start());

    Player& bob = table.join("Bob");
    REQUIRE(waitFor([&]() { return bob.client->status() == Status::Waiting && !bob.client->lobby().isEmpty(); }));
    CHECK(bob.client->seat() == 1);
    CHECK(bob.client->lobby()[0].name == "Ann");
    CHECK(bob.client->lobby()[1].name == "Bob");
    CHECK(bob.client->lobby()[3].open);
    CHECK_FALSE(table.host.canStart());

    // A player who leaves the lobby frees the seat.
    Player& cid = table.join("Cid");
    REQUIRE(waitFor([&]() { return cid.client->seat() == 3; }));
    cid.client->leave();
    REQUIRE(waitFor([&]() { return table.host.lobby()[3].open; }));

    Player& dan = table.join("Dan");
    REQUIRE(waitFor([&]() { return dan.client->status() == Status::Waiting; }));
    CHECK(dan.client->seat() == 3);
    CHECK(table.host.canStart());

    // No seat left.
    Player& eve = table.join("Eve");
    REQUIRE(waitFor([&]() { return eve.client->status() == Status::Closed; }));
    CHECK(eve.client->message().contains("no free seat"));

    REQUIRE(table.host.start());
    REQUIRE(waitFor([&]() { return bob.client->status() == Status::Playing && dan.client->status() == Status::Playing; }));
    CHECK(bob.session->role() == GameSession::Role::Client);
    CHECK(bob.session->players()[3].name == "Dan");
    CHECK(bob.session->players()[3].isRemote());
    CHECK(bob.session->players()[1].isLocal());
    CHECK(table.hostSession.players()[1].isRemote());
    CHECK(hash(*bob.session) == hash(table.hostSession));

    // Nobody joins a game in progress.
    Player& fay = table.join("Fay");
    REQUIRE(waitFor([&]() { return fay.client->status() == Status::Closed; }));
    CHECK(fay.client->message().contains("already started"));
}

// ----------------------------------------------------------------- game ---

TEST_CASE("A whole game over the network ends the same at every computer", "[network]")
{
    for (quint64 seed = 1; seed <= 2; ++seed) {
        CAPTURE(seed);
        NetTable table({ here("Ann"), remote(), bot(BotLevel::Normal), remote() });
        table.join("Bob");
        table.join("Cid");
        REQUIRE(waitFor([&]() { return table.host.canStart(); }));
        REQUIRE(table.host.start());
        REQUIRE(waitFor([&]() { return table.inStep(); }));

        std::mt19937_64 random(seed);
        for (int step = 0; step < 3000 && !table.over(); ++step) {
            table.step(random);
        }
        REQUIRE(table.over());
        for (const auto& player : table.players) {
            CHECK(player->session->winner() == table.hostSession.winner());
            CHECK(logTexts(*player->session) == logTexts(table.hostSession));
        }

        // Playing again starts a new game everywhere.
        table.hostSession.restart();
        REQUIRE(waitFor([&]() { return table.inStep() && !table.over(); }));
    }
}

TEST_CASE("The host refuses a command out of turn", "[network]")
{
    NetTable table({ here("Ann"), remote() });
    Player& bob = table.join("Bob");
    REQUIRE(waitFor([&]() { return table.host.canStart(); }));
    table.host.start();
    REQUIRE(waitFor([&]() { return table.inStep(); }));

    // Bob's own computer would not send it; the host must still refuse it.
    const int before = table.turns;
    REQUIRE(table.hostSession.activePlayer() == 0);
    CHECK(table.hostSession.playRemote(1, cbcg::RollDice{ 1 }) == cbcg::RejectReason::WrongPhase);
    CHECK(table.turns == before);
    CHECK(hash(*bob.session) == hash(table.hostSession));
}

// ----------------------------------------------------------- connections ---

TEST_CASE("A player who lost the connection comes back to the same seat", "[network]")
{
    NetTable table({ here("Ann"), remote(), remote() });
    Player& bob = table.join("Bob");
    Player& cid = table.join("Cid");
    REQUIRE(waitFor([&]() { return table.host.canStart(); }));
    table.host.start();
    REQUIRE(waitFor([&]() { return table.inStep(); }));

    std::mt19937_64 random(4);
    for (int step = 0; step < 10 && !table.over(); ++step) {
        table.step(random);
    }

    // Bob and Cid joined at once: either may have either seat.
    const int seat = bob.client->seat();
    bob.client->dropConnection();
    REQUIRE(waitFor([&]() { return bob.client->status() == Status::Reconnecting; }));
    // The game goes on without Bob, until it is his turn.
    REQUIRE(waitFor([&]() { return bob.client->status() == Status::Playing; }));
    CHECK(bob.client->seat() == seat);
    REQUIRE(waitFor([&]() { return table.inStep(); }));
    CHECK(table.hostSession.players()[seat].isRemote());
    CHECK(table.hostSession.players()[seat].name == "Bob");

    for (int step = 0; step < 30 && !table.over(); ++step) {
        table.step(random);
    }
    CHECK(hash(*cid.session) == hash(table.hostSession));
}

TEST_CASE("A bot plays for a player who stays away, until they return", "[network]")
{
    NetTable table({ remote(), here("Ann") });
    table.host.setGracePeriod(50);
    Player& bob = table.join("Bob");
    REQUIRE(waitFor([&]() { return table.host.canStart(); }));
    table.host.start();
    REQUIRE(waitFor([&]() { return table.inStep(); }));
    REQUIRE(table.hostSession.activePlayer() == 0);

    // Bob is away longer than the grace period: the bot plays his turns.
    bob.client->setRetry(400, 20);
    bob.client->dropConnection();
    REQUIRE(waitFor([&]() { return table.hostSession.players()[0].isBot(); }));
    REQUIRE(waitFor([&]() { return table.hostSession.activePlayer() == 1; }));
    CHECK(logTexts(table.hostSession).join('\n').contains("lost the connection"));
    CHECK(logTexts(table.hostSession).join('\n').contains("plays for Bob"));

    // Back: the seat is his again, and his game is the host's.
    REQUIRE(waitFor([&]() { return bob.client->status() == Status::Playing; }));
    REQUIRE(waitFor([&]() { return table.inStep(); }));
    CHECK(table.hostSession.players()[0].isRemote());
    CHECK(bob.session->players()[0].isLocal());
    CHECK(logTexts(table.hostSession).join('\n').contains("Bob is back"));

    std::mt19937_64 random(8);
    while (table.hostSession.activePlayer() != 0 && !table.over()) {
        table.step(random);
    }
    CHECK((bob.session->isHumanTurn() || table.over()));
}

TEST_CASE("A player who leaves is replaced by a bot at once", "[network]")
{
    NetTable table({ here("Ann"), remote() });
    Player& bob = table.join("Bob");
    REQUIRE(waitFor([&]() { return table.host.canStart(); }));
    table.host.start();
    REQUIRE(waitFor([&]() { return table.inStep(); }));

    bob.client->leave();
    REQUIRE(waitFor([&]() { return table.hostSession.players()[1].isBot(); }));
    CHECK(logTexts(table.hostSession).join('\n').contains("Bob left the game"));
}

TEST_CASE("Clients learn that the host closed the table", "[network]")
{
    NetTable table({ here("Ann"), remote() });
    Player& bob = table.join("Bob");
    REQUIRE(waitFor([&]() { return table.host.canStart(); }));
    table.host.start();
    REQUIRE(waitFor([&]() { return table.inStep(); }));

    table.host.close();
    REQUIRE(waitFor([&]() { return bob.client->status() == Status::Closed; }));
    CHECK(bob.client->message().contains("closed the table"));
    CHECK(logTexts(*bob.session).last().contains("closed the table"));
}

TEST_CASE("A silent connection closes", "[network]")
{
    NetConnection::setTimeouts(20, 100);
    QTcpServer server;
    REQUIRE(server.listen(QHostAddress::LocalHost, 0));
    QTcpSocket raw; // never answers the pings
    raw.connectToHost(QHostAddress::LocalHost, server.serverPort());
    REQUIRE(waitFor([&]() { return server.hasPendingConnections(); }));
    NetConnection connection(server.nextPendingConnection());
    bool closed = false;
    QObject::connect(&connection, &NetConnection::closed, [&]() { closed = true; });
    CHECK(waitFor([&]() { return closed; }, 2000));
    NetConnection::setTimeouts(2000, 8000);
}

TEST_CASE("Lines arrive whole however the network cuts them", "[network]")
{
    QTcpServer server;
    REQUIRE(server.listen(QHostAddress::LocalHost, 0));
    QTcpSocket raw;
    raw.connectToHost(QHostAddress::LocalHost, server.serverPort());
    REQUIRE(waitFor([&]() { return server.hasPendingConnections(); }));
    NetConnection connection(server.nextPendingConnection());
    QList<QByteArray> lines;
    QObject::connect(&connection, &NetConnection::lineReceived, [&](const QByteArray& line) { lines << line; });

    raw.write("turn 0 00");
    raw.flush();
    QCoreApplication::processEvents();
    raw.write("00000000000000 0 pass\r\nping\nsync\nhel");
    raw.flush();
    REQUIRE(waitFor([&]() { return lines.size() == 2; }));
    raw.write("lo\n");
    REQUIRE(waitFor([&]() { return lines.size() == 3; }));
    CHECK(lines == QList<QByteArray>{ "turn 0 0000000000000000 0 pass", "sync", "hello" });
}
