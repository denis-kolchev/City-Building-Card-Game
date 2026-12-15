#include "netconnection.h"

#include <QTcpSocket>
#include <QTimer>

namespace {

int pingInterval = 2000;
int silenceLimit = 8000;
/// A line longer than this is not one of ours: the connection closes.
constexpr qsizetype kMaxLine = 64 * 1024;

} // namespace

void NetConnection::setTimeouts(int pingMilliseconds, int silenceMilliseconds)
{
    pingInterval = pingMilliseconds;
    silenceLimit = silenceMilliseconds;
}

NetConnection::NetConnection(QTcpSocket *socket, QObject *parent)
    : QObject(parent)
    , m_socket(socket)
    , m_pingTimer(new QTimer(this))
{
    m_socket->setParent(this);
    m_socket->setSocketOption(QAbstractSocket::LowDelayOption, 1);
    m_socket->setSocketOption(QAbstractSocket::KeepAliveOption, 1);
    m_heard.start();

    connect(m_socket, &QTcpSocket::readyRead, this, &NetConnection::read);
    connect(m_socket, &QTcpSocket::disconnected, this, &NetConnection::finish);
    connect(m_socket, &QTcpSocket::errorOccurred, this, &NetConnection::finish);
    connect(m_pingTimer, &QTimer::timeout, this, &NetConnection::tick);
    m_pingTimer->start(pingInterval);

    if (m_socket->state() != QAbstractSocket::ConnectedState) {
        QTimer::singleShot(0, this, &NetConnection::finish);
    } else if (m_socket->bytesAvailable() > 0) {
        QTimer::singleShot(0, this, &NetConnection::read);
    }
}

NetConnection::~NetConnection()
{
    m_closed = true;
    if (m_socket) {
        m_socket->disconnect(this);
    }
}

void NetConnection::send(const QByteArray& line)
{
    if (m_closed) {
        return;
    }
    m_socket->write(line + '\n');
}

void NetConnection::close()
{
    if (m_closed) {
        return;
    }
    m_closed = true;
    m_pingTimer->stop();

    // The socket outlives this connection until the last lines are sent:
    // deleting it now would drop "refused" or "bye" on the way.
    QTcpSocket *socket = m_socket;
    m_socket = nullptr;
    socket->disconnect(this);
    socket->setParent(nullptr);
    connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    QTimer::singleShot(5000, socket, &QObject::deleteLater);
    socket->disconnectFromHost();
    if (socket->state() == QAbstractSocket::UnconnectedState) {
        socket->deleteLater();
    }
}

void NetConnection::abort()
{
    if (m_closed || !m_socket) {
        return;
    }
    m_socket->abort();
    finish();
}

void NetConnection::read()
{
    if (m_closed || !m_socket) {
        return;
    }
    m_heard.restart();
    m_buffer += m_socket->readAll();
    qsizetype start = 0;
    while (!m_closed) {
        const qsizetype end = m_buffer.indexOf('\n', start);
        if (end < 0) {
            break;
        }
        QByteArray line = m_buffer.mid(start, end - start);
        start = end + 1;
        if (line.endsWith('\r')) {
            line.chop(1);
        }
        if (!line.isEmpty() && line != "ping") {
            emit lineReceived(line);
        }
    }
    m_buffer.remove(0, start);
    if (m_buffer.size() > kMaxLine) {
        abort();
    }
}

void NetConnection::tick()
{
    if (m_heard.elapsed() > silenceLimit) {
        abort();
        return;
    }
    send("ping");
}

void NetConnection::finish()
{
    if (m_closed) {
        return;
    }
    // The lines the peer sent just before it closed still count: "refused", "bye".
    if (m_socket && m_socket->bytesAvailable() > 0) {
        read();
        if (m_closed) {
            return;
        }
    }
    m_closed = true;
    m_pingTimer->stop();
    emit closed();
}
