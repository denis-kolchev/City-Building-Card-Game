#include "landiscovery.h"
#include "networkhost.h"

#include <QDateTime>
#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <QSysInfo>
#include <QTimer>
#include <QUdpSocket>

#include <algorithm>

namespace landiscovery {

namespace {

constexpr const char* kQuery = "cbcg-find";
constexpr const char* kAnswer = "cbcg-table";

} // namespace

QByteArray encodeQuery()
{
    return QByteArray(kQuery) + ' ' + QByteArray::number(netmsg::version());
}

std::optional<int> decodeQuery(const QByteArray& datagram)
{
    const netmsg::Words words = netmsg::words(datagram.trimmed());
    if (words.size() != 2 || words[0] != kQuery) {
        return std::nullopt;
    }
    return netmsg::decodeNumber(words[1], 0, 1 << 30);
}

QByteArray encodeTable(const Table& table)
{
    return QByteArray(kAnswer) + ' ' + QByteArray::number(netmsg::version()) + ' ' + QByteArray::number(table.port)
         + ' ' + QByteArray::number(table.open) + ' ' + QByteArray::number(table.seats) + ' '
         + netmsg::encodeName(table.name);
}

std::optional<Table> decodeTable(const QByteArray& datagram)
{
    const netmsg::Words words = netmsg::words(datagram.trimmed());
    if (words.size() != 6 || words[0] != kAnswer) {
        return std::nullopt;
    }
    const auto version = netmsg::decodeNumber(words[1], 0, 1 << 30);
    const auto port = netmsg::decodeNumber(words[2], 1, 65535);
    const auto seats = netmsg::decodeNumber(words[4], 0, 64);
    const auto open = netmsg::decodeNumber(words[3], 0, seats.value_or(0));
    if (!version || !port || !seats || !open) {
        return std::nullopt;
    }
    Table table;
    table.port = quint16(*port);
    table.open = *open;
    table.seats = *seats;
    table.name = netmsg::decodeName(words[5]);
    table.compatible = *version == netmsg::version();
    return table;
}

} // namespace landiscovery

// --------------------------------------------------------------- beacon ---

LanBeacon::LanBeacon(NetworkHost *host, QObject *parent)
    : QObject(parent)
    , m_host(host)
    , m_socket(new QUdpSocket(this))
    , m_name(QSysInfo::machineHostName())
{
    connect(m_socket, &QUdpSocket::readyRead, this, &LanBeacon::readPending);
}

bool LanBeacon::listen(quint16 port)
{
    close();
    // Several hosts on one computer share the port; each gets the broadcasts.
    return m_socket->bind(QHostAddress::AnyIPv4, port, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
}

void LanBeacon::close()
{
    m_socket->close();
}

bool LanBeacon::isListening() const
{
    return m_socket->state() == QAbstractSocket::BoundState;
}

quint16 LanBeacon::port() const
{
    return m_socket->localPort();
}

QString LanBeacon::errorString() const
{
    return m_socket->errorString();
}

void LanBeacon::readPending()
{
    while (m_socket->hasPendingDatagrams()) {
        const QNetworkDatagram datagram = m_socket->receiveDatagram(512);
        if (!datagram.isValid() || !landiscovery::decodeQuery(datagram.data())) {
            continue;
        }
        if (!m_host || !m_host->isOpen() || m_host->isStarted()) {
            continue;
        }
        landiscovery::Table table;
        table.port = m_host->port();
        table.name = m_name;
        const QVector<netmsg::LobbySeat> seats = m_host->lobby();
        table.seats = int(seats.size());
        table.open = int(std::count_if(seats.begin(), seats.end(), [](const auto& seat) { return seat.open; }));
        m_socket->writeDatagram(datagram.makeReply(landiscovery::encodeTable(table)));
    }
}

// --------------------------------------------------------------- finder ---

LanFinder::LanFinder(QObject *parent)
    : QObject(parent)
    , m_socket(new QUdpSocket(this))
    , m_timer(new QTimer(this))
{
    connect(m_socket, &QUdpSocket::readyRead, this, &LanFinder::readPending);
    connect(m_timer, &QTimer::timeout, this, [this]() {
        forgetOld();
        ask();
    });
}

LanFinder::~LanFinder()
{
    blockSignals(true);
    stop();
}

void LanFinder::setTiming(int intervalMilliseconds, int keepMilliseconds)
{
    m_interval = intervalMilliseconds;
    m_keep = keepMilliseconds;
    if (m_timer->isActive()) {
        m_timer->start(m_interval);
    }
}

bool LanFinder::start()
{
    stop();
    if (!m_socket->bind(QHostAddress::AnyIPv4, 0)) {
        return false;
    }
    m_timer->start(m_interval);
    ask();
    return true;
}

void LanFinder::stop()
{
    m_timer->stop();
    m_socket->close();
    if (!m_seen.isEmpty()) {
        m_seen.clear();
        publish();
    }
}

bool LanFinder::isRunning() const
{
    return m_timer->isActive();
}

QList<QHostAddress> LanFinder::broadcastAddresses()
{
    QList<QHostAddress> addresses;
    for (const QNetworkInterface& network : QNetworkInterface::allInterfaces()) {
        const auto flags = network.flags();
        if (!flags.testFlag(QNetworkInterface::IsUp) || !flags.testFlag(QNetworkInterface::IsRunning)
            || !flags.testFlag(QNetworkInterface::CanBroadcast) || flags.testFlag(QNetworkInterface::IsLoopBack)) {
            continue;
        }
        for (const QNetworkAddressEntry& entry : network.addressEntries()) {
            const QHostAddress broadcast = entry.broadcast();
            if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol && !broadcast.isNull()
                && !addresses.contains(broadcast)) {
                addresses << broadcast;
            }
        }
    }
    // Some systems send this one out of one network only, so it goes last.
    addresses << QHostAddress(QHostAddress::Broadcast);
    // A host on this computer answers too.
    addresses << QHostAddress(QHostAddress::LocalHost);
    return addresses;
}

void LanFinder::ask()
{
    const QByteArray query = landiscovery::encodeQuery();
    const QList<QHostAddress> targets = m_targets.isEmpty() ? broadcastAddresses() : m_targets;
    for (const QHostAddress& target : targets) {
        m_socket->writeDatagram(query, target, m_discoveryPort);
    }
}

void LanFinder::readPending()
{
    bool changed = false;
    while (m_socket->hasPendingDatagrams()) {
        const QNetworkDatagram datagram = m_socket->receiveDatagram(512);
        if (!datagram.isValid()) {
            continue;
        }
        auto table = landiscovery::decodeTable(datagram.data());
        if (!table) {
            continue;
        }
        // An IPv4 sender, however the system reports it.
        bool isIPv4 = false;
        const quint32 ipv4 = datagram.senderAddress().toIPv4Address(&isIPv4);
        table->address = isIPv4 ? QHostAddress(ipv4) : datagram.senderAddress();

        auto same = std::find_if(m_seen.begin(), m_seen.end(), [&](const Seen& seen) {
            return seen.table.port == table->port && seen.table.address == table->address;
        });
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (same == m_seen.end()) {
            m_seen.push_back({ *table, now });
            changed = true;
        } else {
            const auto& old = same->table;
            changed = changed || old.name != table->name || old.open != table->open || old.seats != table->seats
                   || old.compatible != table->compatible;
            same->table = *table;
            same->at = now;
        }
    }
    if (changed) {
        publish();
    }
}

void LanFinder::forgetOld()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const auto old = std::remove_if(m_seen.begin(), m_seen.end(), [&](const Seen& seen) { return now - seen.at > m_keep; });
    if (old != m_seen.end()) {
        m_seen.erase(old, m_seen.end());
        publish();
    }
}

void LanFinder::publish()
{
    m_tables.clear();
    for (const Seen& seen : std::as_const(m_seen)) {
        // A host on this computer that also answered from a network address shows once.
        if (seen.table.address.isLoopback()) {
            const bool alsoOutside = std::any_of(m_seen.begin(), m_seen.end(), [&](const Seen& other) {
                return !other.table.address.isLoopback() && other.table.port == seen.table.port
                    && NetworkHost::localAddresses().contains(other.table.address.toString());
            });
            if (alsoOutside) {
                continue;
            }
        }
        m_tables.push_back(seen.table);
    }
    std::sort(m_tables.begin(), m_tables.end(), [](const auto& a, const auto& b) {
        if (a.joinable() != b.joinable()) {
            return a.joinable();
        }
        return QString::localeAwareCompare(a.name, b.name) < 0;
    });
    emit tablesChanged();
}
