#ifndef TABLEWINDOW_H
#define TABLEWINDOW_H

// The game window, laid out and behaving as the Mac app (apple/): the setup
// screen first, then the table with the market on top, the players' tables
// below and the turn panel on the right.

#include "../../logic/gamesession.h"

#include <QHash>
#include <QMainWindow>
#include <QPointer>
#include <QVector>
#include <QWidget>

class CardFlightLayer;
class LobbyWidget;
class MarketWidget;
class NetworkClient;
class NetworkHost;
class PlayerBoardWidget;
class QButtonGroup;
class QComboBox;
class QGridLayout;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class QTimer;
class QVBoxLayout;
class RerollDialog;
class SwapDialog;
class TurnPanel;
class VictoryOverlay;

/// The number of players, their names and who of them are bots or people
/// at other computers.
class SetupWidget : public QWidget
{
    Q_OBJECT

public:
    explicit SetupWidget(QWidget *parent = nullptr);

signals:
    /// Remote seats ask for a network game, hosted here.
    void startRequested(const QVector<GameSession::Seat>& seats);
    void joinRequested();

private:
    void setPlayerCount(int count);
    void requestStart();
    /// "Open Table" when someone plays from another computer.
    void refreshStartButton();

    int m_playerCount = 2;
    QPushButton *m_start = nullptr;
    QVector<QWidget *> m_rows;
    QVector<QLineEdit *> m_names;
    QVector<QComboBox *> m_players;
};

/// The table of one game.
class GameView : public QWidget
{
    Q_OBJECT

public:
    explicit GameView(GameSession *session, QWidget *parent = nullptr);

    /// Scales the market and the players' tables so they fit the window
    /// without scrolling; otherwise they keep their natural size and scroll.
    void setFitToWindow(bool fit);
    bool fitsToWindow() const { return m_fitToWindow; }

signals:
    void newGameRequested();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void rebuildBoards();
    void refresh();
    void refreshDialogs();
    void startFlight(int flightId, int player, CardId card);
    void scrollToActive();
    /// Picks the largest scale at which the table fits the window.
    void fitNow();
    void scheduleFit();
    void setScale(qreal scale);
    /// The content's height at the current scale for the width; -1 if it
    /// does not fit the width at all.
    int contentHeight(int width) const;

    GameSession *m_session;
    QScrollArea *m_scroll;
    QWidget *m_content;
    QVBoxLayout *m_contentLayout;
    MarketWidget *m_market;
    QGridLayout *m_boardsGrid;
    QVector<PlayerBoardWidget *> m_boards;
    TurnPanel *m_turnPanel;
    CardFlightLayer *m_flightLayer;
    VictoryOverlay *m_victory;
    QPointer<RerollDialog> m_reroll;
    QPointer<SwapDialog> m_swap;
    int m_shownActive = -1;
    /// The turn passed while a bought card was flying: scroll once it lands.
    bool m_scrollAfterFlight = false;
    bool m_fitToWindow = false;
    qreal m_scale = 1.0;
    QTimer *m_fitTimer;
};

class TableWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit TableWindow(QWidget *parent = nullptr);

    GameSession *session() const { return m_session; }

private:
    void start(const QVector<GameSession::Seat>& seats);
    void joinNetworkGame();
    /// Closes the table or leaves it, and drops the network.
    void closeNetwork();

    GameSession *m_session;
    QStackedWidget *m_stack;
    SetupWidget *m_setup;
    LobbyWidget *m_lobby;
    GameView *m_game;
    NetworkHost *m_host = nullptr;
    NetworkClient *m_client = nullptr;
};

#endif // TABLEWINDOW_H
