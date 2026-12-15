#ifndef TABLEDIALOGS_H
#define TABLEDIALOGS_H

// The Radio Tower and Business Center dialogs and the victory screen, as in
// GameView.swift of the Mac app. Bots decide without dialogs.

#include "../../logic/gamesession.h"

#include <QDialog>
#include <QWidget>

#include <optional>

class DiceWidget;
class QButtonGroup;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QVBoxLayout;

/// Radio Tower: keep the roll or throw the dice again.
class RerollDialog : public QDialog
{
    Q_OBJECT

public:
    RerollDialog(GameSession *session, QWidget *parent);

    /// Closing by Esc or the title bar is not an answer.
    void reject() override {}
};

/// Business Center: give one of your establishments for one of an opponent's.
class SwapDialog : public QDialog
{
    Q_OBJECT

public:
    SwapDialog(GameSession *session, QWidget *parent);

    void reject() override {}

private:
    QVector<int> opponents() const;
    QVector<CardId> giveOptions() const;
    QVector<CardId> takeOptions() const;
    std::optional<GameSession::SwapChoice> choice() const;
    void refill();
    void fillRow(QHBoxLayout *row, const QVector<CardId>& cards, int owner, std::optional<CardId>& selection);

    GameSession *m_session;
    int m_opponent = -1;
    std::optional<CardId> m_give;
    std::optional<CardId> m_take;
    QHBoxLayout *m_giveRow;
    QHBoxLayout *m_takeRow;
    QPushButton *m_swap;
};

/// The end of the game: the winner and the final standings.
class VictoryOverlay : public QWidget
{
    Q_OBJECT

public:
    VictoryOverlay(GameSession *session, QWidget *parent);

    /// Fills in the standings and fades in.
    void present();

signals:
    void newGame();
    void playAgain();

protected:
    void paintEvent(QPaintEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    GameSession *m_session;
    QWidget *m_panel;
    QLabel *m_title;
    QWidget *m_standings;
    QPushButton *m_playAgain;
};

#endif // TABLEDIALOGS_H
