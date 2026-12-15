#include "networkhost.h"
#include "netconnection.h"

#include <QHostAddress>
#include <QNetworkInterface>
#include <QRandomGenerator>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>

namespace {

/// The bot that plays for a person who is away.
constexpr cbcg::BotLevel kStandIn = cbcg::BotLevel::Normal;

QByteArray newToken()
{
    QByteArray token;
    for (int i = 0; i < 2; ++i) {
        token += QByteArray::number(QRandomGenerator::global()->generate64(), 16).rightJustified(16, '0');
    }
    return token;
}

} // namespace

NetworkHost::NetworkHost(GameSession *session, QObject *parent)
    : QObject(parent)
    , m_session(session)
    , m_server(new QTcpServer(this))
{
    connect(m_server, &QTcpServer::newConnection, this, &NetworkHost::accept);

    connect(m_session, &GameSession::turnPlayed, this, [this](const cbcg::protocol::Turn& turn) {
        if (m_started) {
            sendAll("turn " + QByteArray::fromStdString(cbcg::protocol::encode(turn)));
        }
    });
    // The first game and every game played again.
    connect(m_session, &GameSession::gameStarted, this, [this]() {
        if (!m_started || m_session->role() != GameSession::Role::Host) {
            return;
        }
        for (int index = 0; index < m_places.size(); ++index) {
            sendGame(index, "start");
        }
    });
}

NetworkHost::~NetworkHost()
{
    blockSignals(true);
    close();
}

bool NetworkHost::open(const QVector<GameSession::Seat>& seats, quint16 port)
{
    close();
    m_error.clear();
    if (seats.size() < GameSession::kMinPlayers || seats.size() > GameSession::kMaxPlayers) {
        m_error = tr("A game needs %1 to %2 players.").arg(GameSession::kMinPlayers).arg(GameSession::kMaxPlayers);
        return false;
    }
    if (!m_server->listen(QHostAddress::Any, port)) {
        m_error = m_server->errorString();
        return false;
    }
    m_places.clear();
    for (const GameSession::Seat& seat : seats) {
        Place place;
        place.seat = seat;
        if (seat.remote) {
            place.seat.bot.reset();
            place.seat.name.clear();
        }
        m_places.push_back(place);
    }
    m_started = false;
    emit lobbyChanged();
    return true;
}

void NetworkHost::close()
{
    const bool wasOpen = m_server->isListening() || !m_places.isEmpty();
    for (Place& place : m_places) {
        if (place.connection) {
            place.connection->send("bye");
            place.connection->close();
            place.connection->deleteLater();
            place.connection = nullptr;
        }
        delete place.grace;
        place.grace = nullptr;
    }
    for (NetConnection *connection : std::as_const(m_newcomers)) {
        connection->close();
        connection->deleteLater();
    }
    m_newcomers.clear();
    m_places.clear();
    m_server->close();
    m_started = false;
    if (wasOpen) {
        emit lobbyChanged();
    }
}

bool NetworkHost::isOpen() const
{
    return m_server->isListening();
}

quint16 NetworkHost::port() const
{
    return m_server->serverPort();
}

QStringList NetworkHost::localAddresses()
{
    QStringList addresses;
    for (const QHostAddress& address : QNetworkInterface::allAddresses()) {
        if (address.protocol() == QAbstractSocket::IPv4Protocol && !address.isLoopback()
            && !address.isInSubnet(QHostAddress(QStringLiteral("169.254.0.0")), 16)) {
            addresses << address.toString();
        }
    }
    return addresses;
}

QVector<netmsg::LobbySeat> NetworkHost::lobby() const
{
    QVector<netmsg::LobbySeat> seats;
    for (int index = 0; index < m_places.size(); ++index) {
        const Place& place = m_places[index];
        netmsg::LobbySeat seat;
        seat.bot = place.seat.bot;
        seat.open = place.seat.remote && !place.connection;
        seat.name = seat.open ? QString() : nameOf(index);
        seats.push_back(seat);
    }
    return seats;
}

bool NetworkHost::canStart() const
{
    if (!isOpen() || m_places.isEmpty()) {
        return false;
    }
    for (const Place& place : m_places) {
        if (place.seat.remote && !place.connection) {
            return false;
        }
    }
    return true;
}

bool NetworkHost::start()
{
    if (!canStart()) {
        return false;
    }
    m_started = true;
    m_session->host(sessionSeats());
    return true;
}

QVector<GameSession::Seat> NetworkHost::sessionSeats() const
{
    QVector<GameSession::Seat> seats;
    for (int index = 0; index < m_places.size(); ++index) {
        GameSession::Seat seat = m_places[index].seat;
        seat.name = nameOf(index);
        if (m_places[index].botPlays) {
            seat.bot = kStandIn;
            seat.remote = false;
        }
        seats.push_back(seat);
    }
    return seats;
}

QString NetworkHost::nameOf(int index) const
{
    const QString name = m_places[index].seat.name.trimmed();
    if (!name.isEmpty()) {
        return name;
    }
    const auto& seat = m_places[index].seat;
    return seat.bot ? GameSession::botName(*seat.bot) : GameSession::defaultName(index);
}

int NetworkHost::placeOf(const NetConnection *connection) const
{
    for (int index = 0; index < m_places.size(); ++index) {
        if (m_places[index].connection == connection) {
            return index;
        }
    }
    return -1;
}

// ------------------------------------------------------------- arrivals ---

void NetworkHost::accept()
{
    while (QTcpSocket *socket = m_server->nextPendingConnection()) {
        auto *connection = new NetConnection(socket, this);
        m_newcomers.push_back(connection);
        connect(connection, &NetConnection::lineReceived, this, [this, connection](const QByteArray& line) {
            receive(connection, line);
        });
        connect(connection, &NetConnection::closed, this, [this, connection]() { lost(connection, false); });
    }
}

void NetworkHost::receive(NetConnection *connection, const QByteArray& line)
{
    const netmsg::Words words = netmsg::words(line);
    const QByteArray& kind = words.front();

    if (m_newcomers.contains(connection)) {
        if (kind == "hello") {
            hello(connection, words);
        }
        return;
    }

    const int index = placeOf(connection);
    if (index < 0) {
        return;
    }
    if (kind == "cmd") {
        const auto command = cbcg::protocol::decodeCommand(netmsg::rest(words, 1).toStdString());
        if (!command || !m_started) {
            return;
        }
        if (const auto reason = m_session->playRemote(index, *command)) {
            connection->send("rejected " + QByteArray::number(int(*reason)));
        }
    } else if (kind == "sync") {
        if (m_started) {
            sendGame(index, "state");
        }
    } else if (kind == "bye") {
        lost(connection, true);
    }
}

void NetworkHost::hello(NetConnection *connection, const netmsg::Words& words)
{
    auto refuse = [&](const QByteArray& reason) {
        connection->send("refused " + reason);
        m_newcomers.removeAll(connection);
        connection->close();
        connection->deleteLater();
    };

    if (words.size() != 4 || netmsg::decodeNumber(words[1], 0, 1 << 30) != netmsg::version()) {
        refuse("version");
        return;
    }
    const QByteArray token = words[2];
    const QString name = netmsg::decodeName(words[3]).trimmed();

    // A player coming back takes their own seat.
    if (token != "-") {
        for (int index = 0; index < m_places.size(); ++index) {
            if (m_places[index].seat.remote && m_places[index].token == token) {
                if (NetConnection *old = m_places[index].connection) {
                    // The old connection has not noticed yet that it is gone.
                    m_places[index].connection = nullptr;
                    old->disconnect(this);
                    old->close();
                    old->deleteLater();
                }
                seat(index, connection, m_places[index].seat.name);
                return;
            }
        }
    }
    if (m_started) {
        refuse("started");
        return;
    }
    for (int index = 0; index < m_places.size(); ++index) {
        if (m_places[index].seat.remote && !m_places[index].connection) {
            seat(index, connection, name);
            return;
        }
    }
    refuse("full");
}

void NetworkHost::seat(int index, NetConnection *connection, const QString& name)
{
    Place& place = m_places[index];
    m_newcomers.removeAll(connection);
    place.connection = connection;
    if (place.token.isEmpty()) {
        place.token = newToken();
    }
    place.seat.name = name.isEmpty() ? GameSession::defaultName(index) : name;
    connection->send("welcome " + QByteArray::number(index) + ' ' + place.token);

    if (!m_started) {
        sendLobby();
        return;
    }

    // Back in the game.
    delete place.grace;
    place.grace = nullptr;
    const bool wasAway = place.away || place.botPlays;
    place.away = false;
    if (place.botPlays) {
        place.botPlays = false;
        m_session->setSeat(index, { place.seat.name, std::nullopt, true });
    }
    sendGame(index, "state");
    if (wasAway) {
        m_session->note(tr("%1 is back").arg(place.seat.name));
        sendAll("back " + QByteArray::number(index), index);
    }
}

// ------------------------------------------------------------ departures ---

void NetworkHost::lost(NetConnection *connection, bool leaving)
{
    if (m_newcomers.removeAll(connection) > 0) {
        connection->deleteLater();
        return;
    }
    const int index = placeOf(connection);
    if (index < 0) {
        return;
    }
    Place& place = m_places[index];
    place.connection = nullptr;
    connection->disconnect(this);
    connection->close();
    connection->deleteLater();

    if (!m_started) {
        // The seat is open again.
        place.token.clear();
        place.seat.name.clear();
        sendLobby();
        return;
    }

    place.away = true;
    m_session->note(leaving ? tr("%1 left the game").arg(place.seat.name)
                            : tr("%1 lost the connection").arg(place.seat.name));
    sendAll("away " + QByteArray::number(index));
    if (leaving) {
        letBotPlay(index);
        return;
    }
    delete place.grace;
    place.grace = new QTimer(this);
    place.grace->setSingleShot(true);
    connect(place.grace, &QTimer::timeout, this, [this, index]() { letBotPlay(index); });
    place.grace->start(m_gracePeriod);
}

void NetworkHost::letBotPlay(int index)
{
    if (index < 0 || index >= m_places.size()) {
        return;
    }
    Place& place = m_places[index];
    if (place.connection || place.botPlays) {
        return;
    }
    place.botPlays = true;
    if (place.grace) {
        place.grace->deleteLater();
        place.grace = nullptr;
    }
    m_session->setSeat(index, { place.seat.name, kStandIn, false });
    m_session->note(tr("%1 plays for %2").arg(GameSession::botName(kStandIn), place.seat.name));
    sendAll("bot " + QByteArray::number(index) + ' ' + netmsg::botWord(kStandIn));
}

// --------------------------------------------------------------- sending ---

void NetworkHost::sendLobby()
{
    sendAll("lobby " + netmsg::encodeLobby(lobby()));
    emit lobbyChanged();
}

void NetworkHost::sendGame(int index, const QByteArray& kind)
{
    NetConnection *connection = m_places[index].connection;
    if (!connection || !m_session->isPlaying()) {
        return;
    }
    QVector<GameSession::Seat> seats;
    for (const auto& player : m_session->players()) {
        seats.push_back(player.seat());
    }
    connection->send(kind + ' ' + QByteArray::number(index) + ' ' + netmsg::encodeSeats(seats) + ' '
                     + QByteArray::fromStdString(cbcg::protocol::encode(m_session->state())));
}

void NetworkHost::sendAll(const QByteArray& line, int except)
{
    for (int index = 0; index < m_places.size(); ++index) {
        if (index != except && m_places[index].connection) {
            m_places[index].connection->send(line);
        }
    }
}
