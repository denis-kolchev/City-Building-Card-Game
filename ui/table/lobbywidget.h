#ifndef LOBBYWIDGET_H
#define LOBBYWIDGET_H

// The network game before it starts: the host's open table with the seats
// filling up, or the form to join a table and the seats it shows.

#include "../../net/networkclient.h"
#include "../../net/networkhost.h"

#include <QPointer>
#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QVBoxLayout;

class LobbyWidget : public QWidget
{
    Q_OBJECT

public:
    explicit LobbyWidget(QWidget *parent = nullptr);

    /// The host's open table.
    void showHost(NetworkHost *host);
    /// The form to join a table.
    void showJoin(NetworkClient *client);

    /// The port a host opens its table on; kept between runs.
    static quint16 hostPort();

signals:
    /// Back to the setup screen.
    void back();

private:
    void refreshHost();
    void refreshJoin();
    void join();
    void fillSeats(QVBoxLayout *list, const QVector<netmsg::LobbySeat>& seats, int you);

    QPointer<NetworkHost> m_host;
    QPointer<NetworkClient> m_client;
    QStackedWidget *m_pages;

    // The host's page.
    QLabel *m_address;
    QVBoxLayout *m_hostSeats;
    QPushButton *m_start;

    // The join page.
    QLineEdit *m_name;
    QLineEdit *m_hostAddress;
    QSpinBox *m_port;
    QLabel *m_status;
    QWidget *m_joinSeatsPanel;
    QVBoxLayout *m_joinSeats;
    QPushButton *m_join;
};

#endif // LOBBYWIDGET_H
