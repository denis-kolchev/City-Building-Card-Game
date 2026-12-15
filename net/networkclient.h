#pragma once

// A player at another computer than the host. It joins the host's table,
// shows the lobby, and during the game keeps its GameSession in step with the
// host: the host's turns are replayed, the player's commands go to the host.
// A lost connection is tried again for a while with the same seat.

#include "netmessages.h"

#include <QObject>
#include <QVector>

class NetConnection;
class QTcpSocket;
class QTimer;

class NetworkClient : public QObject
{
    Q_OBJECT

public:
    enum class Status {
        Idle,
        Connecting,
        Waiting,      // seated, the host has not started the game
        Playing,
        Reconnecting, // lost the connection during the game
        Closed,       // see message()
    };

    explicit NetworkClient(GameSession *session, QObject *parent = nullptr);
    ~NetworkClient() override;

    void join(const QString& address, quint16 port, const QString& name);
    /// Tells the host and closes the connection.
    void leave();

    Status status() const { return m_status; }
    /// Why the connection closed, or what is going on.
    QString message() const { return m_message; }
    /// This computer's seat; -1 before the host gives one.
    int seat() const { return m_seat; }
    QVector<netmsg::LobbySeat> lobby() const { return m_lobby; }

    /// How often and how many times to try again after a lost connection.
    void setRetry(int intervalMilliseconds, int attempts);
    /// Breaks the connection as a failing network would; for tests.
    void dropConnection();

signals:
    void statusChanged();
    void lobbyChanged();

private:
    void connectNow();
    void connected(QTcpSocket *socket);
    void socketFailed(QTcpSocket *socket);
    void receive(const QByteArray& line);
    void lost();
    void retry();
    void setStatus(Status status, const QString& message = QString());
    void dropSocket();
    void send(const QByteArray& line);
    QString playerName(int index) const;

    GameSession *m_session;
    QTcpSocket *m_socket = nullptr;  // while connecting
    NetConnection *m_connection = nullptr;
    QTimer *m_retryTimer;
    Status m_status = Status::Idle;
    QString m_message;
    QString m_address;
    quint16 m_port = 0;
    QString m_name;
    QByteArray m_token;
    int m_seat = -1;
    QVector<netmsg::LobbySeat> m_lobby;
    bool m_syncing = false;
    int m_retryInterval = 2000;
    int m_retryAttempts = 15;
    int m_attemptsLeft = 0;
};
