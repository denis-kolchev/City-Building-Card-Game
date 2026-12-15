#pragma once

// The host of a network game. It opens the table on a port, seats the people
// who join, starts the game in its GameSession and keeps every client in step:
// their commands go to GameSession::playRemote(), and every turn the session
// plays goes out to all of them.
//
// A person who loses the connection keeps the seat: after a grace period a
// Normal bot plays for them, and they take the seat back when they return.

#include "netmessages.h"

#include <QObject>
#include <QStringList>
#include <QVector>

class NetConnection;
class QTcpServer;
class QTimer;

class NetworkHost : public QObject
{
    Q_OBJECT

public:
    explicit NetworkHost(GameSession *session, QObject *parent = nullptr);
    ~NetworkHost() override;

    /// Opens the table: the remote seats wait for people at other computers,
    /// the others are this computer's people and bots. Port 0 takes any free port.
    bool open(const QVector<GameSession::Seat>& seats, quint16 port = netmsg::kDefaultPort);
    /// Tells the clients and closes the table.
    void close();

    bool isOpen() const;
    bool isStarted() const { return m_started; }
    quint16 port() const;
    QString errorString() const { return m_error; }

    QVector<netmsg::LobbySeat> lobby() const;
    /// Every remote seat is taken.
    bool canStart() const;
    /// Starts the game in the session; false while a seat is open.
    bool start();

    /// How long a lost person's seat waits before a bot plays for them.
    void setGracePeriod(int milliseconds) { m_gracePeriod = milliseconds; }

    /// The addresses at which the others can reach this computer.
    static QStringList localAddresses();

signals:
    /// Someone joined or left the lobby.
    void lobbyChanged();

private:
    struct Place {
        GameSession::Seat seat;     // as chosen at the setup
        NetConnection *connection = nullptr;
        QByteArray token;
        bool away = false;          // lost the connection during the game
        bool botPlays = false;      // a bot plays for the person who is away
        QTimer *grace = nullptr;
    };

    void accept();
    void receive(NetConnection *connection, const QByteArray& line);
    void hello(NetConnection *connection, const netmsg::Words& words);
    void seat(int index, NetConnection *connection, const QString& name);
    void lost(NetConnection *connection, bool leaving);
    void letBotPlay(int index);

    void sendLobby();
    void sendGame(int index, const QByteArray& kind);
    void sendAll(const QByteArray& line, int except = -1);
    QVector<GameSession::Seat> sessionSeats() const;
    int placeOf(const NetConnection *connection) const;
    QString nameOf(int index) const;

    GameSession *m_session;
    QTcpServer *m_server;
    QVector<Place> m_places;
    QList<NetConnection *> m_newcomers; // no hello yet
    bool m_started = false;
    int m_gracePeriod = 20000;
    QString m_error;
};
