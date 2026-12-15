// GameSession as host and as client, joined directly without a network.

#include "sessiontesting.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>

using namespace sessiontest;
using Seat = GameSession::Seat;
using cbcg::BotLevel;

namespace {

/// A host and one client per remote seat; the client's commands reach the
/// host and the host's turns reach every client at once.
struct Table {
    GameSession host;
    QVector<Seat> seats;
    std::vector<std::unique_ptr<GameSession>> clients; // by seat; null for the host's own seats
    int turns = 0;

    explicit Table(QVector<Seat> hostSeats, quint64 seed = 1)
        : seats(std::move(hostSeats))
    {
        host.setBotDelay(0);
        host.host(seats, seed);
        QObject::connect(&host, &GameSession::turnPlayed, &host, [this](const cbcg::protocol::Turn& turn) {
            ++turns;
            for (auto& client : clients) {
                if (client) {
                    client->playTurn(turn);
                }
            }
        });
        for (int seat = 0; seat < seats.size(); ++seat) {
            if (!seats[seat].remote) {
                clients.push_back(nullptr);
                continue;
            }
            auto client = std::make_unique<GameSession>();
            client->join(host.state(), seatsFor(seats, seat));
            QObject::connect(client.get(), &GameSession::commandRequested, &host, [this, seat](const cbcg::Command& command) {
                host.playRemote(seat, command);
            });
            clients.push_back(std::move(client));
        }
    }

    GameSession* client(int seat) { return clients[seat].get(); }

    bool over() const { return host.phase() == cbcg::Phase::GameOver; }

    /// One move of the active player: a client's person, a person at the
    /// host, or a bot at the host.
    void step(std::mt19937_64& random)
    {
        const int active = host.activePlayer();
        const auto& player = host.players()[active];
        if (player.isBot()) {
            const int before = turns;
            REQUIRE(waitFor([&]() { return turns > before; }));
        } else if (player.isRemote()) {
            act(*client(active), randomCommand(*client(active), random));
        } else {
            act(host, randomCommand(host, random));
        }
    }
};

Seat person(const QString& name, bool remote = true) { return { name, std::nullopt, remote }; }
Seat bot(BotLevel level) { return { QString(), level, false }; }

} // namespace

TEST_CASE("Clients replaying the host's turns keep the host's game and log", "[roles]")
{
    for (quint64 seed = 1; seed <= 6; ++seed) {
        CAPTURE(seed);
        Table table({ person("Ann"), person("Bob", false), person("Cid"), bot(BotLevel::Normal) }, seed);
        std::mt19937_64 random(seed);

        for (int step = 0; step < 3000 && !table.over(); ++step) {
            table.step(random);
            for (int seat : { 0, 2 }) {
                REQUIRE(hash(*table.client(seat)) == hash(table.host));
            }
        }
        REQUIRE(table.over());
        for (int seat : { 0, 2 }) {
            const GameSession& client = *table.client(seat);
            CHECK(client.winner() == table.host.winner());
            CHECK(logTexts(client) == logTexts(table.host));
        }
    }
}

TEST_CASE("Each computer lets only its own person act", "[roles]")
{
    Table table({ person("Ann"), person("Bob", false), person("Cid") });
    GameSession& ann = *table.client(0);
    GameSession& cid = *table.client(2);

    CHECK(ann.isHumanTurn());
    CHECK_FALSE(cid.isHumanTurn());
    CHECK_FALSE(table.host.isHumanTurn());

    int requests = 0;
    QObject::connect(&cid, &GameSession::commandRequested, [&]() { ++requests; });
    cid.rollDice(1);
    CHECK(requests == 0);
    CHECK(table.turns == 0);

    ann.rollDice(1);
    CHECK(table.turns == 1);
    CHECK(hash(cid) == hash(table.host));
}

TEST_CASE("The host refuses commands out of turn without a trace", "[roles]")
{
    Table table({ person("Ann"), person("Bob", false), bot(BotLevel::Easy) });
    const QStringList log = logTexts(table.host);
    const auto before = hash(table.host);

    CHECK(table.host.playRemote(2, cbcg::RollDice{ 1 }) == cbcg::RejectReason::WrongPhase); // a bot's seat
    CHECK(table.host.playRemote(1, cbcg::RollDice{ 1 }) == cbcg::RejectReason::WrongPhase); // the host's own person
    CHECK(table.host.playRemote(0, cbcg::RollDice{ 2 }) == cbcg::RejectReason::NeedsRailwayStation);
    CHECK(table.host.playRemote(0, cbcg::Buy{ CardId::Cafe }) == cbcg::RejectReason::WrongPhase);
    CHECK(table.host.playRemote(7, cbcg::Pass{}) == cbcg::RejectReason::WrongPhase);

    CHECK(hash(table.host) == before);
    CHECK(logTexts(table.host) == log);
    CHECK(table.host.notice().isEmpty());
    CHECK(table.turns == 0);

    CHECK(table.host.playRemote(0, cbcg::RollDice{ 1 }) == std::nullopt);
    CHECK(table.turns == 1);
}

TEST_CASE("A refusal from the host shows at the client", "[roles]")
{
    Table table({ person("Ann"), person("Bob", false) });
    GameSession& ann = *table.client(0);
    ann.showRejection(cbcg::RejectReason::NotEnoughCoins);
    CHECK_FALSE(ann.notice().isEmpty());
    CHECK(ann.log().back().style == GameSession::LogEntry::Style::Warning);
}

TEST_CASE("A client that lost track catches up with the host's state", "[roles]")
{
    Table table({ person("Ann"), person("Bob", false) });
    GameSession& ann = *table.client(0);
    int desyncs = 0;
    QObject::connect(&ann, &GameSession::desynced, [&]() { ++desyncs; });

    ann.rollDice(1);
    REQUIRE(hash(ann) == hash(table.host));

    // A turn that does not fit: another hash.
    cbcg::protocol::Turn wrong{ ann.activePlayer(), cbcg::Pass{}, {}, 42 };
    CHECK_FALSE(ann.playTurn(wrong));
    CHECK(desyncs == 1);

    ann.resync(table.host.state(), seatsFor(table.seats, 0));
    CHECK(hash(ann) == hash(table.host));
    CHECK(ann.role() == GameSession::Role::Client);

    // And the game goes on.
    std::mt19937_64 random(3);
    for (int step = 0; step < 200 && !table.over(); ++step) {
        table.step(random);
        REQUIRE(hash(ann) == hash(table.host));
    }
}

TEST_CASE("A bot can take a lost person's seat and give it back", "[roles]")
{
    Table table({ person("Ann"), person("Bob", false) }, 5);
    table.host.setSeat(0, { QString(), BotLevel::Normal, false });
    table.client(0)->setSeat(0, { QString(), BotLevel::Normal, false });
    CHECK(table.host.players()[0].name == "Ann");
    CHECK_FALSE(table.client(0)->isHumanTurn());

    // The bot plays Ann's turn at the host.
    REQUIRE(waitFor([&]() { return table.host.activePlayer() == 1; }));
    CHECK(hash(*table.client(0)) == hash(table.host));

    table.host.setSeat(0, person("Ann"));
    table.client(0)->setSeat(0, person("Ann", false));
    std::mt19937_64 random(9);
    while (table.host.activePlayer() != 0 && !table.over()) {
        table.step(random);
    }
    CHECK(table.client(0)->isHumanTurn());
}

TEST_CASE("Only the host and an offline game start again", "[roles]")
{
    Table table({ person("Ann"), person("Bob", false) });
    GameSession& ann = *table.client(0);
    int started = 0;
    QObject::connect(&ann, &GameSession::gameStarted, [&]() { ++started; });
    ann.restart();
    CHECK(started == 0);

    table.host.restart();
    CHECK(table.host.role() == GameSession::Role::Host);
    CHECK(table.host.players()[0].isRemote());

    GameSession offline;
    offline.start({ person("Ann", false), bot(BotLevel::Easy) });
    offline.restart();
    CHECK(offline.role() == GameSession::Role::Offline);
    offline.leave();
    CHECK_FALSE(offline.isNetworkGame());
}
