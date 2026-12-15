#include "networkclient.h"
#include "netconnection.h"

#include <QHostAddress>
#include <QTcpSocket>
#include <QTimer>

NetworkClient::NetworkClient(GameSession *session, QObject *parent)
    : QObject(parent)
    , m_session(session)
    , m_retryTimer(new QTimer(this))
{
    m_retryTimer->setSingleShot(true);
    connect(m_retryTimer, &QTimer::timeout, this, &NetworkClient::retry);

    connect(m_session, &GameSession::commandRequested, this, [this](const cbcg::Command& command) {
        if (m_status == Status::Playing && !m_syncing) {
            send("cmd " + QByteArray::fromStdString(cbcg::protocol::encode(command)));
        }
    });
    connect(m_session, &GameSession::desynced, this, [this]() {
        if (!m_syncing) {
            m_syncing = true;
            send("sync");
        }
    });
}

NetworkClient::~NetworkClient()
{
    // Nobody listens any more.
    blockSignals(true);
    leave();
}

void NetworkClient::setRetry(int intervalMilliseconds, int attempts)
{
    m_retryInterval = intervalMilliseconds;
    m_retryAttempts = attempts;
}

void NetworkClient::join(const QString& address, quint16 port, const QString& name)
{
    leave();
    m_address = address.trimmed();
    m_port = port;
    m_name = name.trimmed();
    m_token.clear();
    m_seat = -1;
    m_lobby.clear();
    setStatus(Status::Connecting, tr("Connecting to %1…").arg(m_address));
    connectNow();
}

void NetworkClient::leave()
{
    m_retryTimer->stop();
    if (m_connection) {
        m_connection->send("bye");
    }
    dropSocket();
    if (m_status != Status::Idle && m_status != Status::Closed) {
        setStatus(Status::Idle);
    }
}

void NetworkClient::dropConnection()
{
    if (m_connection) {
        m_connection->abort();
    }
}

void NetworkClient::dropSocket()
{
    if (m_connection) {
        m_connection->disconnect(this);
        m_connection->close();
        m_connection->deleteLater();
        m_connection = nullptr;
    }
    if (m_socket) {
        m_socket->disconnect(this);
        m_socket->abort();
        m_socket->deleteLater();
        m_socket = nullptr;
    }
}

void NetworkClient::connectNow()
{
    dropSocket();
    auto *socket = new QTcpSocket(this);
    m_socket = socket;
    connect(socket, &QTcpSocket::connected, this, [this, socket]() { connected(socket); });
    connect(socket, &QTcpSocket::errorOccurred, this, [this, socket]() { socketFailed(socket); });
    socket->connectToHost(m_address, m_port);
}

void NetworkClient::connected(QTcpSocket *socket)
{
    if (socket != m_socket) {
        return;
    }
    socket->disconnect(this);
    m_socket = nullptr;
    m_connection = new NetConnection(socket, this);
    connect(m_connection, &NetConnection::lineReceived, this, &NetworkClient::receive);
    connect(m_connection, &NetConnection::closed, this, &NetworkClient::lost);
    send("hello " + QByteArray::number(netmsg::version()) + ' ' + (m_token.isEmpty() ? QByteArray("-") : m_token)
         + ' ' + netmsg::encodeName(m_name));
}

void NetworkClient::socketFailed(QTcpSocket *socket)
{
    if (socket != m_socket) {
        return;
    }
    const QString error = socket->errorString();
    dropSocket();
    if (m_status == Status::Reconnecting) {
        m_retryTimer->start(m_retryInterval);
    } else {
        setStatus(Status::Closed, tr("Could not connect to %1: %2").arg(m_address, error));
    }
}

void NetworkClient::lost()
{
    dropSocket();
    if (m_status == Status::Playing && m_session->isPlaying()) {
        m_attemptsLeft = m_retryAttempts;
        m_session->note(tr("Lost the connection to the host. Reconnecting…"));
        setStatus(Status::Reconnecting, tr("Reconnecting to %1…").arg(m_address));
        m_retryTimer->start(m_retryInterval);
    } else if (m_status == Status::Reconnecting) {
        m_retryTimer->start(m_retryInterval);
    } else if (m_status != Status::Closed) {
        setStatus(Status::Closed, tr("Lost the connection to the host."));
    }
}

void NetworkClient::retry()
{
    if (m_status != Status::Reconnecting) {
        return;
    }
    if (m_attemptsLeft-- <= 0) {
        m_session->note(tr("Could not reconnect to the host."));
        setStatus(Status::Closed, tr("Could not reconnect to the host."));
        return;
    }
    connectNow();
}

void NetworkClient::send(const QByteArray& line)
{
    if (m_connection) {
        m_connection->send(line);
    }
}

void NetworkClient::setStatus(Status status, const QString& message)
{
    if (status == m_status && message == m_message) {
        return;
    }
    m_status = status;
    m_message = message;
    emit statusChanged();
}

QString NetworkClient::playerName(int index) const
{
    if (m_session->isPlaying() && index >= 0 && index < m_session->players().size()) {
        return m_session->players()[index].name;
    }
    return GameSession::defaultName(index);
}

void NetworkClient::receive(const QByteArray& line)
{
    const netmsg::Words words = netmsg::words(line);
    const QByteArray& kind = words.front();
    const auto seatAt = [&](qsizetype at) -> std::optional<int> {
        if (at >= words.size() || !m_session->isPlaying()) {
            return std::nullopt;
        }
        return netmsg::decodeNumber(words[at], 0, int(m_session->players().size()) - 1);
    };

    if (kind == "welcome" && words.size() == 3) {
        m_seat = netmsg::decodeNumber(words[1], 0, cbcg::kMaxPlayers - 1).value_or(-1);
        m_token = words[2];
        if (m_status == Status::Connecting) {
            setStatus(Status::Waiting, tr("Waiting for the host to start the game…"));
        }
    } else if (kind == "refused") {
        const QByteArray reason = words.value(1);
        const QString text = reason == "version" ? tr("The host plays another version of the game.")
                           : reason == "full"    ? tr("There is no free seat at this table.")
                           : reason == "started" ? tr("The game has already started.")
                                                 : tr("The host refused to seat you.");
        dropSocket();
        if (m_status == Status::Reconnecting) {
            m_session->note(text);
        }
        setStatus(Status::Closed, text);
    } else if (kind == "lobby") {
        qsizetype at = 1;
        if (auto lobby = netmsg::decodeLobby(words, at)) {
            m_lobby = *lobby;
            emit lobbyChanged();
        }
    } else if ((kind == "start" || kind == "state") && words.size() > 2) {
        const auto seat = netmsg::decodeNumber(words[1], 0, cbcg::kMaxPlayers - 1);
        qsizetype at = 2;
        const auto seats = netmsg::decodeSeats(words, at);
        const auto state = cbcg::protocol::decodeState(netmsg::rest(words, at).toStdString());
        if (!seat || !seats || !state || state->players.size() != size_t(seats->size())) {
            return;
        }
        m_seat = *seat;
        m_syncing = false;
        const bool returning = m_status == Status::Reconnecting;
        const auto mine = netmsg::markOwnSeat(*seats, m_seat);
        if (kind == "start") {
            m_session->join(*state, mine);
        } else {
            m_session->resync(*state, mine);
        }
        setStatus(Status::Playing);
        if (returning) {
            m_session->note(tr("Reconnected to the host."));
        }
    } else if (kind == "turn") {
        if (m_syncing || m_status != Status::Playing) {
            return;
        }
        if (const auto turn = cbcg::protocol::decodeTurn(netmsg::rest(words, 1).toStdString())) {
            m_session->playTurn(*turn); // a turn that does not fit asks for the state
        } else {
            m_syncing = true;
            send("sync");
        }
    } else if (kind == "rejected" && words.size() == 2) {
        if (const auto reason = netmsg::decodeNumber(words[1], 0, int(cbcg::RejectReason::InvalidSwap))) {
            m_session->showRejection(cbcg::RejectReason(*reason));
        }
    } else if (kind == "away") {
        if (const auto seat = seatAt(1)) {
            m_session->note(tr("%1 lost the connection").arg(playerName(*seat)));
        }
    } else if (kind == "bot") {
        const auto seat = seatAt(1);
        const auto level = netmsg::decodeBot(words.value(2));
        if (seat && level) {
            m_session->setSeat(*seat, { QString(), level, false });
            m_session->note(tr("%1 plays for %2").arg(GameSession::botName(*level), playerName(*seat)));
        }
    } else if (kind == "back") {
        if (const auto seat = seatAt(1)) {
            m_session->setSeat(*seat, { QString(), std::nullopt, *seat != m_seat });
            m_session->note(tr("%1 is back").arg(playerName(*seat)));
        }
    } else if (kind == "bye") {
        dropSocket();
        m_retryTimer->stop();
        if (m_session->isPlaying()) {
            m_session->note(tr("The host closed the table."));
        }
        setStatus(Status::Closed, tr("The host closed the table."));
    }
}
