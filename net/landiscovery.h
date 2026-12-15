#pragma once

// Finding the tables in the local network, so nobody types an address.
//
// A computer that looks for tables sends a UDP datagram to the broadcast
// address of each of its networks, on kDiscoveryPort:
//
//   cbcg-find <version>
//
// and every host whose table waits for players answers it directly:
//
//   cbcg-table <version> <port> <open> <seats> <name>
//
// <port> is the TCP port of the table, <open> how many seats wait for a
// person, <seats> how many there are, <name> the host's name (percent-encoded,
// see netmsg::encodeName). A host of another version answers too, so the
// finder can say why its table cannot be joined.

#include "netmessages.h"

#include <QHostAddress>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QVector>

class NetworkHost;
class QTimer;
class QUdpSocket;

namespace landiscovery {

/// The UDP port hosts listen on for the finders.
inline constexpr quint16 kDiscoveryPort = netmsg::kDefaultPort + 1;

/// A table one of the hosts told about.
struct Table {
    QHostAddress address;
    quint16 port = 0;
    QString name;
    int open = 0;
    int seats = 0;
    /// The host runs the same version; only then can one join.
    bool compatible = true;

    bool joinable() const { return compatible && open > 0; }
};

QByteArray encodeQuery();
/// The version the query asks for, or nothing for another datagram.
std::optional<int> decodeQuery(const QByteArray& datagram);
QByteArray encodeTable(const Table& table);
/// A table from the answer; the address is the sender's, set by the caller.
std::optional<Table> decodeTable(const QByteArray& datagram);

} // namespace landiscovery

/// Answers the finders for a host while its table waits for players.
class LanBeacon : public QObject
{
    Q_OBJECT

public:
    explicit LanBeacon(NetworkHost *host, QObject *parent = nullptr);

    /// Starts answering on the port; 0 takes any free port (for tests).
    bool listen(quint16 port = landiscovery::kDiscoveryPort);
    void close();
    bool isListening() const;
    quint16 port() const;
    QString errorString() const;

    /// The name the finders see; the host's player by default.
    void setName(const QString& name) { m_name = name; }

private:
    void readPending();

    QPointer<NetworkHost> m_host;
    QUdpSocket *m_socket;
    QString m_name;
};

/// Looks for tables in the local network and keeps the list fresh.
class LanFinder : public QObject
{
    Q_OBJECT

public:
    explicit LanFinder(QObject *parent = nullptr);
    ~LanFinder() override;

    /// Asks now and then until stop(); the list empties on start.
    bool start();
    void stop();
    bool isRunning() const;

    QVector<landiscovery::Table> tables() const { return m_tables; }

    /// Where the queries go: the hosts' port, and the addresses instead of the
    /// broadcast addresses of this computer's networks. For tests.
    void setDiscoveryPort(quint16 port) { m_discoveryPort = port; }
    void setTargets(const QList<QHostAddress>& targets) { m_targets = targets; }
    /// How often to ask, and how long a table that stopped answering stays.
    void setTiming(int intervalMilliseconds, int keepMilliseconds);

    /// The broadcast addresses of this computer's networks.
    static QList<QHostAddress> broadcastAddresses();

signals:
    void tablesChanged();

private:
    struct Seen {
        landiscovery::Table table;
        qint64 at = 0;
    };

    void ask();
    void readPending();
    void forgetOld();
    void publish();

    QUdpSocket *m_socket;
    QTimer *m_timer;
    QVector<Seen> m_seen;
    QVector<landiscovery::Table> m_tables;
    QList<QHostAddress> m_targets;
    quint16 m_discoveryPort = landiscovery::kDiscoveryPort;
    int m_interval = 1500;
    int m_keep = 5000;
};
