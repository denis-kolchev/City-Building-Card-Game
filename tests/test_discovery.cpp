// Finding the tables in the local network, and reading what the firewalls say.

#include "sessiontesting.h"

#include "net/firewall.h"
#include "net/landiscovery.h"
#include "net/networkclient.h"
#include "net/networkhost.h"

#include <catch2/catch_test_macros.hpp>

using namespace sessiontest;
using Seat = GameSession::Seat;
using Status = NetworkClient::Status;
using firewall::Verdict;

namespace {

Seat here(const QString& name) { return { name, std::nullopt, false }; }
Seat remote() { return { QString(), std::nullopt, true }; }

} // namespace

// ------------------------------------------------------------- messages ---

TEST_CASE("A table and the query survive the trip", "[discovery]")
{
    CHECK(landiscovery::decodeQuery(landiscovery::encodeQuery()) == netmsg::version());

    landiscovery::Table table;
    table.port = 47820;
    table.name = QStringLiteral("Анна у окна");
    table.open = 2;
    table.seats = 4;
    const auto decoded = landiscovery::decodeTable(landiscovery::encodeTable(table));
    REQUIRE(decoded);
    CHECK(decoded->port == 47820);
    CHECK(decoded->name == table.name);
    CHECK(decoded->open == 2);
    CHECK(decoded->seats == 4);
    CHECK(decoded->compatible);
    CHECK(decoded->joinable());

    const auto other = landiscovery::decodeTable("cbcg-table 1 47820 1 2 Bob");
    REQUIRE(other);
    CHECK_FALSE(other->compatible);
    CHECK_FALSE(other->joinable());

    for (const char* bad : { "", "cbcg-find", "cbcg-find x", "hello 1", "cbcg-table 1 0 1 2 a", "cbcg-table 1 80 3 2 a",
                             "cbcg-table 1 80 1 2", "cbcg-table 1 80 -1 2 a" }) {
        CAPTURE(bad);
        CHECK_FALSE(landiscovery::decodeTable(bad));
    }
    for (const char* bad : { "", "cbcg-find", "cbcg-find x", "cbcg-find 1 2", "hello 1" }) {
        CAPTURE(bad);
        CHECK_FALSE(landiscovery::decodeQuery(bad));
    }
}

// ------------------------------------------------------------- the wire ---

TEST_CASE("A finder sees the table while it waits for players", "[discovery]")
{
    GameSession hostSession;
    hostSession.setBotDelay(0);
    NetworkHost host(&hostSession);
    REQUIRE(host.open({ here("Ann"), remote() }, 0));

    LanBeacon beacon(&host);
    beacon.setName(QStringLiteral("Ann"));
    REQUIRE(beacon.listen(0));

    LanFinder finder;
    finder.setDiscoveryPort(beacon.port());
    finder.setTargets({ QHostAddress(QHostAddress::LocalHost) });
    finder.setTiming(50, 400);
    REQUIRE(finder.start());

    REQUIRE(waitFor([&]() { return finder.tables().size() == 1; }));
    landiscovery::Table table = finder.tables().front();
    CHECK(table.name == "Ann");
    CHECK(table.port == host.port());
    CHECK(table.open == 1);
    CHECK(table.seats == 2);
    CHECK(table.address.isLoopback());

    // The seat fills up.
    GameSession bobSession;
    NetworkClient bob(&bobSession);
    bob.join(table.address.toString(), table.port, QStringLiteral("Bob"));
    REQUIRE(waitFor([&]() { return bob.status() == Status::Waiting; }));
    REQUIRE(waitFor([&]() { return !finder.tables().isEmpty() && finder.tables().front().open == 0; }));
    CHECK_FALSE(finder.tables().front().joinable());

    // A game in progress is no table to find.
    REQUIRE(host.start());
    REQUIRE(waitFor([&]() { return finder.tables().isEmpty(); }));

    finder.stop();
    CHECK_FALSE(finder.isRunning());
}

TEST_CASE("The finder asks every network the computer is on", "[discovery]")
{
    const QList<QHostAddress> addresses = LanFinder::broadcastAddresses();
    CHECK(addresses.contains(QHostAddress(QHostAddress::Broadcast)));
    CHECK(addresses.contains(QHostAddress(QHostAddress::LocalHost)));
}

// ------------------------------------------------------------- firewall ---

TEST_CASE("Windows: the app's rules for the networks the computer is on", "[firewall]")
{
    const QByteArray on = "firewall Domain True\nfirewall Private True\nfirewall Public True\n";

    // Nothing to go by.
    CHECK(firewall::windowsVerdict("") == Verdict::Unknown);
    CHECK(firewall::windowsVerdict(on) == Verdict::Unknown);

    // No rule yet: Windows asks.
    CHECK(firewall::windowsVerdict(on + "network Private\n") == Verdict::Asks);

    // "Allow" ticked for private networks only, as Windows offers it.
    const QByteArray privateOnly = "rule Allow Private\nrule Block Public\n";
    CHECK(firewall::windowsVerdict(on + "network Private\n" + privateOnly) == Verdict::Open);
    CHECK(firewall::windowsVerdict(on + "network Public\n" + privateOnly) == Verdict::Blocks);
    CHECK(firewall::windowsVerdict(on + "network DomainAuthenticated\n" + privateOnly) == Verdict::Asks);

    // "Cancel" left block rules everywhere; a block wins over an allow.
    CHECK(firewall::windowsVerdict(on + "network Private\nrule Block Any\nrule Allow Any\n") == Verdict::Blocks);
    CHECK(firewall::windowsVerdict(on + "network Private\nrule Allow Domain,Private,Public\n") == Verdict::Open);

    // The firewall is off for the network.
    CHECK(firewall::windowsVerdict("firewall Public False\r\nnetwork Public\r\nrule Block Public\r\n") == Verdict::Open);
    CHECK(firewall::windowsVerdict("firewall Public NotConfigured\nnetwork Public\n") == Verdict::Asks);
}

TEST_CASE("Linux: ufw's switch", "[firewall]")
{
    CHECK(firewall::ufwEnabled("# comment\nENABLED=yes\nLOGLEVEL=low\n"));
    CHECK(firewall::ufwEnabled("ENABLED=\"yes\"\n"));
    CHECK_FALSE(firewall::ufwEnabled("ENABLED=no\n"));
    CHECK_FALSE(firewall::ufwEnabled(""));
}

TEST_CASE("macOS: the firewall and the app", "[firewall]")
{
    CHECK(firewall::macVerdict("Firewall is disabled. (State = 0)", "") == Verdict::Open);
    CHECK(firewall::macVerdict("", "") == Verdict::Unknown);
    const QByteArray on = "Firewall is enabled. (State = 1)";
    CHECK(firewall::macVerdict(on, "Incoming connection to /x.app is permitted.") == Verdict::Open);
    CHECK(firewall::macVerdict(on, "Incoming connection to /x.app is blocked.") == Verdict::Blocks);
    CHECK(firewall::macVerdict(on, "The application is not part of the firewall") == Verdict::Asks);
}
