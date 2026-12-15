#ifndef TABLEWIDGETS_H
#define TABLEWIDGETS_H

// The parts of the table, as the views of the Mac app: the dice, the market,
// a player's table and the turn panel with the event log.

#include "../../logic/gamesession.h"
#include "cardface.h"

#include <QFrame>
#include <QHash>
#include <QPointer>
#include <QVector>
#include <QWidget>

class FlowLayout;
class QBoxLayout;
class QHBoxLayout;
class QLabel;
class QListWidget;
class QPushButton;
class QStackedWidget;
class QTimer;
class QVariantAnimation;

/// The dice of the last roll, with a short tumble when they change.
class DiceWidget : public QWidget
{
    Q_OBJECT

public:
    explicit DiceWidget(int size = 52, QWidget *parent = nullptr);

    /// Shows the dice; tumbles first when `tumble` is set.
    void setDice(const QVector<int>& dice, bool tumble);

    QSize sizeHint() const override;

    /// One die with pips; 0 draws an empty die.
    static void paintDie(class QPainter& painter, const QRectF& rect, int value);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int m_size;
    QVector<int> m_target;
    QVector<int> m_shown;
    QVector<qreal> m_angles;
    QTimer *m_timer;
    int m_step = 0;
};

/// A coin count in a yellow capsule; the number rolls to its new value.
class CoinLabel : public QWidget
{
    Q_OBJECT

public:
    explicit CoinLabel(QWidget *parent = nullptr);

    void setCoins(int coins, bool animate);
    /// The table's scale: 1 at the natural size.
    void setScale(qreal scale);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QFont numberFont() const;

    qreal m_scale = 1.0;
    int m_coins = 0;
    qreal m_shown = 0;
    QVariantAnimation *m_animation;
};

/// The establishments for sale, in activation order.
class MarketWidget : public QFrame
{
    Q_OBJECT

public:
    explicit MarketWidget(GameSession *session, QWidget *parent = nullptr);

    void rebuild();
    void refresh();
    /// The table's scale: 1 at the natural size, less when fitted into the window.
    void setScale(qreal scale);
    CardFaceWidget *card(CardId id) const { return m_cards.value(id); }

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void applyScale();

    GameSession *m_session;
    qreal m_scale = 1.0;
    QLabel *m_title = nullptr;
    FlowLayout *m_flow = nullptr;
    QHash<CardId, CardFaceWidget *> m_cards;
    QHash<CardId, QLabel *> m_left;
};

/// One player's table: coins, the four landmarks and the establishments.
class PlayerBoardWidget : public QFrame
{
    Q_OBJECT

public:
    PlayerBoardWidget(GameSession *session, int player, QWidget *parent = nullptr);

    int player() const { return m_player; }
    void refresh();
    /// The table's scale: 1 at the natural size, less when fitted into the window.
    void setScale(qreal scale);
    /// The card's place on the table, for the flight; null if it has none.
    CardFaceWidget *card(CardId id) const;
    void bounce(CardId id);

signals:
    /// Establishments came or went: the table may need another height.
    void cardsChanged();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void applyScale();
    int iconSize() const;
    bool isActive() const;
    void refreshHeader();
    void refreshLandmarks();
    void refreshEstablishments();

    GameSession *m_session;
    int m_player;
    qreal m_scale = 1.0;
    QBoxLayout *m_header = nullptr;
    QLabel *m_icon = nullptr;
    QLabel *m_name = nullptr;
    QLabel *m_caption = nullptr;
    CoinLabel *m_coins = nullptr;
    QHash<CardId, CardFaceWidget *> m_landmarks;
    QHash<CardId, CardFaceWidget *> m_establishments;
    QVector<CardId> m_shownOrder;
    QWidget *m_establishmentArea = nullptr;
    FlowLayout *m_flow = nullptr;
    bool m_wasActive = false;
};

/// The right column: whose turn it is, the dice, what can be done now and the
/// event log.
class TurnPanel : public QFrame
{
    Q_OBJECT

public:
    explicit TurnPanel(GameSession *session, QWidget *parent = nullptr);

    void refresh();
    void clearLog();
    void appendLog(const GameSession::LogEntry& entry);
    void tumbleDice();

    /// Keyboard shortcuts of the turn: 1, 2 and Ctrl+Return (Cmd+Return on a Mac).
    void rollOne();
    void rollTwo();
    void buildNothing();

private:
    GameSession *m_session;
    QLabel *m_turnCaption;
    QLabel *m_activeName;
    QLabel *m_activeBot;
    DiceWidget *m_dice;
    QLabel *m_total;
    QStackedWidget *m_actions;
    QPushButton *m_rollOne;
    QPushButton *m_rollTwo;
    QLabel *m_rollHint;
    QLabel *m_phaseText;
    QLabel *m_buildHint;
    QPushButton *m_buildNothing;
    QLabel *m_botText;
    QLabel *m_notice;
    QListWidget *m_log;
};

#endif // TABLEWIDGETS_H
