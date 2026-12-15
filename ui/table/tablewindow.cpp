#include "tablewindow.h"
#include "../languagemanager.h"

#include "../../carddataconfigreader.h"
#include "../../net/landiscovery.h"
#include "cardflight.h"
#include "lobbywidget.h"
#include "tabledialogs.h"
#include "tablestyle.h"
#include "tablewidgets.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QCoreApplication>
#include <QEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QShortcut>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace {

/// The app's mark: an orange circle with two houses.
class AppMark : public QWidget
{
public:
    explicit AppMark(QWidget *parent)
        : QWidget(parent)
    {
        setFixedSize(64, 64);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 149, 0));
        p.drawEllipse(rect().adjusted(1, 1, -1, -1));
        p.setBrush(Qt::white);
        p.drawRoundedRect(QRectF(16, 22, 15, 26), 2, 2);
        p.drawRoundedRect(QRectF(33, 14, 15, 34), 2, 2);
        p.setBrush(QColor(255, 149, 0));
        for (int row = 0; row < 3; ++row) {
            p.drawRect(QRectF(20, 27 + row * 7, 3, 3));
            p.drawRect(QRectF(25, 27 + row * 7, 3, 3));
        }
        for (int row = 0; row < 4; ++row) {
            p.drawRect(QRectF(37, 19 + row * 7, 3, 3));
            p.drawRect(QRectF(42, 19 + row * 7, 3, 3));
        }
    }
};

/// A rounded panel, as a grouped form on the Mac.
class GroupPanel : public QWidget
{
public:
    explicit GroupPanel(QWidget *parent)
        : QWidget(parent)
    {
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(palette().color(QPalette::Base));
        p.drawRoundedRect(QRectF(rect()), 10, 10);
    }
};

/// The "who plays" choice for a person at another computer.
constexpr int kNetworkPlayer = -2;

/// Where the "fit the table to the window" choice is kept.
const QString kFitToWindowKey = QStringLiteral("fitTableToWindow");

/// The smallest scale of a table fitted into the window, and the step of
/// the scales tried: a few steps keep the cards' cache small.
constexpr qreal kMinimumScale = 0.3;
constexpr qreal kScaleStep = 0.025;

} // namespace

// ---------------------------------------------------------------- setup ---

SetupWidget::SetupWidget(QWidget *parent)
    : QWidget(parent)
{
    setAutoFillBackground(true);
    QPalette background = palette();
    background.setColor(QPalette::Window, tablestyle::secondaryBackground(palette()));
    setPalette(background);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(40, 40, 40, 40);
    outer->addStretch();

    auto *column = new QVBoxLayout();
    column->setSpacing(8);
    column->addWidget(new AppMark(this), 0, Qt::AlignHCenter);
    auto *title = new QLabel(tr("City Builder"), this);
    tablestyle::setTitleFont(title, 30);
    column->addWidget(title, 0, Qt::AlignHCenter);
    auto *subtitle = new QLabel(tr("Build all four landmarks before the other mayors do."), this);
    subtitle->setForegroundRole(QPalette::PlaceholderText);
    column->addWidget(subtitle, 0, Qt::AlignHCenter);
    outer->addLayout(column);
    outer->addSpacing(28);

    auto *form = new GroupPanel(this);
    form->setFixedWidth(480);
    auto *formLayout = new QVBoxLayout(form);
    formLayout->setContentsMargins(16, 12, 16, 12);
    formLayout->setSpacing(10);

    // The number of players, as a segmented control.
    auto *countRow = new QHBoxLayout();
    countRow->addWidget(new QLabel(tr("Players"), form));
    countRow->addStretch();
    auto *counts = new QButtonGroup(this);
    for (int count = GameSession::kMinPlayers; count <= GameSession::kMaxPlayers; ++count) {
        auto *button = new QPushButton(QString::number(count), form);
        button->setCheckable(true);
        button->setChecked(count == m_playerCount);
        button->setFixedWidth(56);
        counts->addButton(button, count);
        countRow->addWidget(button);
    }
    connect(counts, &QButtonGroup::idClicked, this, &SetupWidget::setPlayerCount);
    formLayout->addLayout(countRow);

    // A name and who plays for each seat. The first seat is a person's, the
    // others are Normal bots, unless changed.
    for (int index = 0; index < GameSession::kMaxPlayers; ++index) {
        auto *row = new QWidget(form);
        auto *rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        auto *name = new QLineEdit(row);
        name->setPlaceholderText(GameSession::defaultName(index));
        name->setAccessibleName(tr("Name of player %1").arg(index + 1));
        connect(name, &QLineEdit::returnPressed, this, &SetupWidget::requestStart);
        auto *who = new QComboBox(row);
        who->setAccessibleName(tr("Who plays for player %1").arg(index + 1));
        who->addItem(tr("Human"), -1);
        who->insertSeparator(1);
        for (auto level : { GameSession::BotLevel::Easy, GameSession::BotLevel::Normal, GameSession::BotLevel::Hard }) {
            who->addItem(GameSession::botName(level), int(level));
        }
        who->insertSeparator(who->count());
        who->addItem(tr("Network Player"), kNetworkPlayer);
        who->setCurrentIndex(index == 0 ? 0 : who->findData(int(GameSession::BotLevel::Normal)));
        connect(who, &QComboBox::currentIndexChanged, this, &SetupWidget::refreshStartButton);
        rowLayout->addWidget(name, 1);
        rowLayout->addWidget(who);
        formLayout->addWidget(row);
        m_rows.push_back(row);
        m_names.push_back(name);
        m_players.push_back(who);
    }
    outer->addWidget(form, 0, Qt::AlignHCenter);
    outer->addSpacing(28);

    m_start = new QPushButton(tr("Start Game"), this);
    m_start->setMinimumSize(160, 36);
    m_start->setDefault(true);
    connect(m_start, &QPushButton::clicked, this, &SetupWidget::requestStart);
    outer->addWidget(m_start, 0, Qt::AlignHCenter);
    outer->addSpacing(8);
    auto *join = new QPushButton(tr("Join a Network Game\u2026"), this);
    join->setFlat(true);
    join->setCursor(Qt::PointingHandCursor);
    connect(join, &QPushButton::clicked, this, &SetupWidget::joinRequested);
    outer->addWidget(join, 0, Qt::AlignHCenter);
    outer->addStretch();

    setPlayerCount(m_playerCount);
}

void SetupWidget::setPlayerCount(int count)
{
    m_playerCount = count;
    for (int index = 0; index < m_rows.size(); ++index) {
        m_rows[index]->setVisible(index < count);
    }
    refreshStartButton();
}

void SetupWidget::refreshStartButton()
{
    if (!m_start) {
        return;
    }
    bool network = false;
    for (int index = 0; index < m_playerCount && index < m_players.size(); ++index) {
        network = network || m_players[index]->currentData().toInt() == kNetworkPlayer;
    }
    m_start->setText(network ? tr("Open Table") : tr("Start Game"));
}

void SetupWidget::requestStart()
{
    QVector<GameSession::Seat> seats;
    for (int index = 0; index < m_playerCount; ++index) {
        GameSession::Seat seat;
        seat.name = m_names[index]->text();
        const int level = m_players[index]->currentData().toInt();
        if (level >= 0) {
            seat.bot = GameSession::BotLevel(level);
        }
        seat.remote = level == kNetworkPlayer;
        seats.push_back(seat);
    }
    emit startRequested(seats);
}

// ----------------------------------------------------------------- game ---

GameView::GameView(GameSession *session, QWidget *parent)
    : QWidget(parent)
    , m_session(session)
    , m_fitTimer(new QTimer(this))
{
    m_fitTimer->setSingleShot(true);
    m_fitTimer->setInterval(0);
    connect(m_fitTimer, &QTimer::timeout, this, &GameView::fitNow);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_content = new QWidget(m_scroll);
    m_contentLayout = new QVBoxLayout(m_content);
    m_contentLayout->setContentsMargins(16, 16, 16, 16);
    m_contentLayout->setSpacing(16);
    m_market = new MarketWidget(session, m_content);
    m_contentLayout->addWidget(m_market);
    m_boardsGrid = new QGridLayout();
    m_boardsGrid->setSpacing(14);
    m_contentLayout->addLayout(m_boardsGrid);
    m_contentLayout->addStretch();
    m_scroll->setWidget(m_content);
    layout->addWidget(m_scroll, 1);

    // In the scrolled content, so the flight scrolls with the cards.
    m_flightLayer = new CardFlightLayer(m_content);
    m_content->installEventFilter(this);
    // A fitted table follows the window's size.
    m_scroll->viewport()->installEventFilter(this);

    auto *divider = new QFrame(this);
    divider->setFrameShape(QFrame::VLine);
    divider->setFrameShadow(QFrame::Plain);
    divider->setForegroundRole(QPalette::Mid);
    layout->addWidget(divider);

    m_turnPanel = new TurnPanel(session, this);
    m_turnPanel->setFixedWidth(300);
    layout->addWidget(m_turnPanel);

    m_victory = new VictoryOverlay(session, this);
    connect(m_victory, &VictoryOverlay::newGame, this, &GameView::newGameRequested);
    connect(m_victory, &VictoryOverlay::playAgain, m_session, &GameSession::restart);

    // The turn's keys: 1 and 2 roll, Ctrl+Return (Cmd+Return on a Mac) builds nothing.
    auto shortcut = [this](const QKeySequence& keys, void (TurnPanel::*action)()) {
        auto *s = new QShortcut(keys, this);
        connect(s, &QShortcut::activated, m_turnPanel, action);
    };
    shortcut(QKeySequence(Qt::Key_1), &TurnPanel::rollOne);
    shortcut(QKeySequence(Qt::Key_2), &TurnPanel::rollTwo);
    shortcut(QKeySequence(Qt::CTRL | Qt::Key_Return), &TurnPanel::buildNothing);
    shortcut(QKeySequence(Qt::CTRL | Qt::Key_Enter), &TurnPanel::buildNothing);

    connect(session, &GameSession::gameStarted, this, [this]() {
        m_victory->hide();
        m_turnPanel->clearLog();
        m_shownActive = -1;
        m_scrollAfterFlight = false;
        rebuildBoards();
    });
    connect(session, &GameSession::changed, this, &GameView::refresh);
    connect(session, &GameSession::logAppended, m_turnPanel, &TurnPanel::appendLog);
    connect(session, &GameSession::diceRolled, m_turnPanel, &TurnPanel::tumbleDice);
    connect(session, &GameSession::flightStarted, this, [this](int id, int player, CardId card) {
        // After the layout has made room for the new card.
        QTimer::singleShot(0, this, [this, id, player, card]() { startFlight(id, player, card); });
    });
    connect(m_flightLayer, &CardFlightLayer::landed, session, &GameSession::land);
    connect(session, &GameSession::cardLanded, this, [this](int player, CardId card) {
        if (player >= 0 && player < m_boards.size()) {
            m_boards[player]->bounce(card);
        }
        if (m_scrollAfterFlight) {
            m_scrollAfterFlight = false;
            scrollToActive();
        }
    });

    m_market->rebuild();
}

void GameView::rebuildBoards()
{
    for (PlayerBoardWidget *board : m_boards) {
        delete board;
    }
    m_boards.clear();

    const int count = int(m_session->players().size());
    const int columns = count == 3 ? 3 : 2;
    for (int column = 0; column < 3; ++column) {
        m_boardsGrid->setColumnStretch(column, column < columns ? 1 : 0);
    }
    for (int player = 0; player < count; ++player) {
        auto *board = new PlayerBoardWidget(m_session, player, m_content);
        board->setScale(m_scale);
        connect(board, &PlayerBoardWidget::cardsChanged, this, &GameView::scheduleFit);
        m_boardsGrid->addWidget(board, player / columns, player % columns, Qt::AlignTop);
        m_boards.push_back(board);
    }
    m_market->rebuild();
    m_flightLayer->raise();
    scheduleFit();
}

void GameView::setFitToWindow(bool fit)
{
    m_fitToWindow = fit;
    const Qt::ScrollBarPolicy policy = fit ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded;
    m_scroll->setVerticalScrollBarPolicy(policy);
    m_scroll->setHorizontalScrollBarPolicy(policy);
    if (fit) {
        fitNow();
    } else {
        m_fitTimer->stop();
        setScale(1.0);
    }
}

void GameView::scheduleFit()
{
    if (m_fitToWindow) {
        m_fitTimer->start();
    }
}

void GameView::setScale(qreal scale)
{
    if (qFuzzyCompare(m_scale, scale)) {
        return;
    }
    m_scale = scale;
    const int margin = tablestyle::scaled(16, scale);
    m_contentLayout->setContentsMargins(margin, margin, margin, margin);
    m_contentLayout->setSpacing(tablestyle::scaled(16, scale));
    m_boardsGrid->setSpacing(tablestyle::scaled(14, scale));
    m_market->setScale(scale);
    for (PlayerBoardWidget *board : std::as_const(m_boards)) {
        board->setScale(scale);
    }

    // The layouts and the widgets keep their sizes for the old scale: forget
    // them all, so the next measure sees the new one.
    for (QWidget *widget : m_content->findChildren<QWidget *>()) {
        widget->updateGeometry();
    }
    for (QLayout *layout : m_content->findChildren<QLayout *>()) {
        layout->invalidate();
    }
    m_contentLayout->invalidate();
}

int GameView::contentHeight(int width) const
{
    if (m_contentLayout->totalMinimumSize().width() > width) {
        return -1;
    }
    return m_contentLayout->hasHeightForWidth() ? m_contentLayout->totalHeightForWidth(width)
                                                 : m_contentLayout->totalSizeHint().height();
}

void GameView::fitNow()
{
    m_fitTimer->stop();
    if (!m_fitToWindow) {
        return;
    }
    const QSize available = m_scroll->viewport()->size();
    if (available.isEmpty()) {
        return;
    }
    auto fits = [&](qreal scale) {
        setScale(scale);
        const int height = contentHeight(available.width());
        return height >= 0 && height <= available.height();
    };
    auto scaleAt = [](int step) { return 1.0 - step * kScaleStep; };

    // The steps from the natural size (0) down to the smallest scale; the
    // larger the scale, the taller the table, so the first that fits wins.
    const int last = qRound((1.0 - kMinimumScale) / kScaleStep);
    int best = last;
    if (fits(scaleAt(0))) {
        best = 0;
    } else {
        int tooLarge = 0;
        int fitting = last;
        while (fitting - tooLarge > 1) {
            const int middle = (tooLarge + fitting) / 2;
            if (fits(scaleAt(middle))) {
                fitting = middle;
            } else {
                tooLarge = middle;
            }
        }
        best = fitting;
    }
    setScale(scaleAt(best));
    m_content->layout()->activate();
}

void GameView::refresh()
{
    if (!m_session->isPlaying()) {
        return;
    }
    m_market->refresh();
    for (PlayerBoardWidget *board : m_boards) {
        board->refresh();
    }
    m_turnPanel->refresh();
    refreshDialogs();

    // With four players some tables are below the fold: show the new player's
    // table when the turn passes, after the bought card has landed.
    if (m_shownActive != m_session->activePlayer()) {
        m_shownActive = m_session->activePlayer();
        if (m_session->flight()) {
            m_scrollAfterFlight = true;
        } else {
            QTimer::singleShot(0, this, &GameView::scrollToActive);
        }
    }

    if (m_session->phase() == cbcg::Phase::GameOver && !m_victory->isVisible()) {
        m_victory->present();
    }
}

/// Shown while a person's game is in the phase; the dialog itself decides
/// how to leave it. Bots decide without dialogs.
void GameView::refreshDialogs()
{
    const bool reroll = m_session->phase() == cbcg::Phase::RerollDecision && m_session->isHumanTurn();
    if (reroll && !m_reroll) {
        m_reroll = new RerollDialog(m_session, this);
        m_reroll->setAttribute(Qt::WA_DeleteOnClose);
        m_reroll->open();
    } else if (!reroll && m_reroll) {
        m_reroll->accept();
    }

    const bool swap = m_session->phase() == cbcg::Phase::BusinessSwap && m_session->isHumanTurn();
    if (swap && !m_swap) {
        m_swap = new SwapDialog(m_session, this);
        m_swap->setAttribute(Qt::WA_DeleteOnClose);
        m_swap->open();
    } else if (!swap && m_swap) {
        m_swap->accept();
    }
}

void GameView::startFlight(int flightId, int player, CardId card)
{
    const auto flight = m_session->flight();
    if (!flight || flight->id != flightId) {
        return;
    }
    // The bought card may need a new row: fit the table first, so the card
    // flies to its place at the new scale.
    if (m_fitTimer->isActive()) {
        fitNow();
    }
    m_content->layout()->activate();

    // A landmark is built on the buyer's own table: nothing to fly.
    CardFaceWidget *from = m_market->card(card);
    if (!from || player < 0 || player >= m_boards.size()) {
        m_session->land(flightId);
        return;
    }
    const QRectF fromRect(from->mapTo(m_content, from->cardRect().topLeft()), from->cardRect().size());

    QRectF toRect;
    if (CardFaceWidget *to = m_boards[player]->card(card)) {
        toRect = QRectF(to->mapTo(m_content, to->cardRect().topLeft()), to->cardRect().size());
    } else {
        // A compact card's place in the middle of the table.
        const QRect board = m_boards[player]->geometry();
        const QSize compact = cardface::cardSize(cardface::Style::Compact) * m_scale;
        toRect = QRectF(board.center().x() - compact.width() / 2.0, board.center().y() - compact.height() / 2.0,
                        compact.width(), compact.height());
    }
    m_flightLayer->fly(flightId, m_session->card(card), fromRect, toRect);
}

void GameView::scrollToActive()
{
    const int active = m_session->activePlayer();
    if (active < 0 || active >= m_boards.size()) {
        return;
    }
    // The bottom of the active table at the bottom of the view, if it is not in view.
    QWidget *board = m_boards[active];
    QScrollBar *bar = m_scroll->verticalScrollBar();
    const int top = board->mapTo(m_content, QPoint(0, 0)).y();
    const int bottom = top + board->height();
    const int viewHeight = m_scroll->viewport()->height();
    int target = bar->value();
    if (bottom > bar->value() + viewHeight) {
        target = bottom - viewHeight + 16;
    } else if (top < bar->value()) {
        target = top - 16;
    }
    target = qBound(bar->minimum(), target, bar->maximum());
    if (target == bar->value()) {
        return;
    }
    auto *animation = new QPropertyAnimation(bar, "value", this);
    animation->setDuration(350);
    animation->setEasingCurve(QEasingCurve::InOutQuad);
    animation->setEndValue(target);
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

bool GameView::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_content && event->type() == QEvent::Resize) {
        m_flightLayer->setGeometry(m_content->rect());
    }
    if (watched == m_scroll->viewport() && event->type() == QEvent::Resize) {
        scheduleFit();
    }
    return QWidget::eventFilter(watched, event);
}

// --------------------------------------------------------------- window ---

TableWindow::TableWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_session(new GameSession(this))
    , m_stack(new QStackedWidget(this))
{
    CardDataConfigReader reader;
    m_session->setCardCatalog(reader.readCatalog());

    m_setup = new SetupWidget(m_stack);
    m_lobby = new LobbyWidget(m_stack);
    m_game = new GameView(m_session, m_stack);
    m_stack->addWidget(m_setup);
    m_stack->addWidget(m_lobby);
    m_stack->addWidget(m_game);
    setCentralWidget(m_stack);

    connect(m_setup, &SetupWidget::startRequested, this, &TableWindow::start);
    connect(m_setup, &SetupWidget::joinRequested, this, &TableWindow::joinNetworkGame);
    connect(m_lobby, &LobbyWidget::back, this, [this]() {
        closeNetwork();
        m_stack->setCurrentWidget(m_setup);
    });
    connect(m_game, &GameView::newGameRequested, m_session, &GameSession::leave);
    connect(m_session, &GameSession::gameStarted, this, [this]() { m_stack->setCurrentWidget(m_game); });
    connect(m_session, &GameSession::gameLeft, this, [this]() {
        closeNetwork();
        m_stack->setCurrentWidget(m_setup);
    });

    QMenu *game = menuBar()->addMenu(tr("&Game"));
    QAction *newGame = game->addAction(tr("&New Game"), m_session, &GameSession::leave);
    newGame->setShortcut(QKeySequence::New);
    newGame->setEnabled(false);
    connect(m_session, &GameSession::changed, newGame, [this, newGame]() { newGame->setEnabled(m_session->isPlaying()); });
    game->addSeparator();
    QAction *quit = game->addAction(tr("&Quit"), qApp, &QApplication::quit);
    quit->setShortcut(QKeySequence::Quit);
    quit->setMenuRole(QAction::QuitRole);

    QMenu *view = menuBar()->addMenu(tr("&View"));
    QAction *fit = view->addAction(tr("&Fit Table to Window"));
    fit->setCheckable(true);
    fit->setToolTip(tr("Scale the market and the players' tables so they fit the window without scrolling."));
    fit->setChecked(QSettings().value(kFitToWindowKey, false).toBool());
    m_game->setFitToWindow(fit->isChecked());
    connect(fit, &QAction::toggled, this, [this](bool checked) {
        QSettings().setValue(kFitToWindowKey, checked);
        m_game->setFitToWindow(checked);
    });

    QMenu *language = menuBar()->addMenu(tr("&Language"));
    auto *group = new QActionGroup(language);
    group->setExclusive(true);
    for (const QString& locale : LanguageManager::languages()) {
        QAction *action = language->addAction(LanguageManager::displayName(locale));
        action->setCheckable(true);
        action->setChecked(LanguageManager::currentLanguage() == locale);
        action->setData(locale);
        group->addAction(action);
    }
    connect(group, &QActionGroup::triggered, this, [](QAction *action) {
        if (LanguageManager::setLanguage(action->data().toString())) {
            QMessageBox::information(qApp->activeWindow(),
                                     QCoreApplication::translate("TableWindow", "Language"),
                                     QCoreApplication::translate("TableWindow", "Restart the app to apply the selected language."));
        }
    });

    setWindowTitle(tr("City Builder"));
    setMinimumSize(1000, 680);
    resize(1280, 820);
}

// -------------------------------------------------------------- network ---

void TableWindow::start(const QVector<GameSession::Seat>& seats)
{
    const bool network = std::any_of(seats.begin(), seats.end(), [](const auto& seat) { return seat.remote; });
    if (!network) {
        m_session->start(seats);
        return;
    }

    closeNetwork();
    m_host = new NetworkHost(m_session, this);
    if (!m_host->open(seats, LobbyWidget::hostPort())) {
        QMessageBox::warning(this, tr("Network Game"),
                             tr("Could not open the table on port %1: %2")
                                 .arg(LobbyWidget::hostPort())
                                 .arg(m_host->errorString()));
        closeNetwork();
        return;
    }
    // The others find the table without typing its address. A host on this
    // computer that already answers on the port shares it.
    auto *beacon = new LanBeacon(m_host, m_host);
    const auto own = std::find_if(seats.begin(), seats.end(), [](const auto& seat) { return !seat.remote && !seat.bot; });
    if (own != seats.end() && !own->name.trimmed().isEmpty()) {
        beacon->setName(own->name.trimmed());
    }
    beacon->listen();

    m_lobby->showHost(m_host);
    m_stack->setCurrentWidget(m_lobby);
}

void TableWindow::joinNetworkGame()
{
    closeNetwork();
    m_client = new NetworkClient(m_session, this);
    // The game itself shows what goes wrong once it has started.
    connect(m_client, &NetworkClient::statusChanged, this, [this]() {
        if (m_client && m_client->status() == NetworkClient::Status::Closed && m_session->isPlaying()) {
            QMessageBox::information(this, tr("Network Game"), m_client->message());
        }
    });
    m_lobby->showJoin(m_client);
    m_stack->setCurrentWidget(m_lobby);
}

void TableWindow::closeNetwork()
{
    if (m_host) {
        m_host->close();
        m_host->deleteLater();
        m_host = nullptr;
    }
    if (m_client) {
        m_client->blockSignals(true);
        m_client->leave();
        m_client->deleteLater();
        m_client = nullptr;
    }
}
