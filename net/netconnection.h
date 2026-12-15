#pragma once

// One TCP connection that carries lines of text (see netmessages.h). It
// notices a peer that went silent: both sides send "ping" every few seconds,
// and a connection that hears nothing for longer closes.

#include <QByteArray>
#include <QElapsedTimer>
#include <QObject>

class QTcpSocket;
class QTimer;

class NetConnection : public QObject
{
    Q_OBJECT

public:
    /// Takes a connected socket.
    explicit NetConnection(QTcpSocket *socket, QObject *parent = nullptr);
    ~NetConnection() override;

    /// Sends one line; a newline is added.
    void send(const QByteArray& line);
    /// Sends what is still queued, then closes; closed() does not come.
    void close();
    /// Breaks the connection at once, as a failing network would: closed() comes.
    void abort();

    bool isOpen() const { return !m_closed; }

    /// How often to ping and how long a silence closes the connection; for tests.
    static void setTimeouts(int pingMilliseconds, int silenceMilliseconds);

signals:
    void lineReceived(const QByteArray& line);
    /// The peer closed the connection or went silent, or the network failed.
    void closed();

private:
    void read();
    void tick();
    void finish();

    QTcpSocket *m_socket;
    QTimer *m_pingTimer;
    QElapsedTimer m_heard;
    QByteArray m_buffer;
    bool m_closed = false;
};
