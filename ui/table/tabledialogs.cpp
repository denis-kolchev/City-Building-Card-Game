#include "tabledialogs.h"

#include "cardface.h"
#include "tablestyle.h"
#include "tablewidgets.h"

#include <QButtonGroup>
#include <QEvent>
#include <QGraphicsDropShadowEffect>
#include <QGraphicsOpacityEffect>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QVBoxLayout>

#include <algorithm>

namespace {

QLabel *titleLabel(const QString& text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    tablestyle::setTitleFont(label, 22);
    return label;
}

} // namespace

// ---------------------------------------------------------- Radio Tower ---

RerollDialog::RerollDialog(GameSession *session, QWidget *parent)
    : QDialog(parent, Qt::Dialog | Qt::CustomizeWindowHint | Qt::WindowTitleHint)
{
    setWindowTitle(tr("Radio Tower"));
    setModal(true);
    setFixedWidth(380);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(30, 30, 30, 30);
    layout->setSpacing(20);

    auto *title = titleLabel(tr("Radio Tower"), this);
    title->setAlignment(Qt::AlignCenter);
    layout->addWidget(title);

    if (const GameSession::Player *active = session->active()) {
        auto *text = new QLabel(tr("%1 rolled %2. Keep the roll or roll again?").arg(active->name).arg(session->diceTotal()), this);
        text->setWordWrap(true);
        text->setAlignment(Qt::AlignCenter);
        layout->addWidget(text);
    }

    auto *dice = new DiceWidget(64, this);
    dice->setDice(session->dice(), false);
    layout->addWidget(dice, 0, Qt::AlignHCenter);

    auto *buttons = new QHBoxLayout();
    auto *keep = new QPushButton(tr("Keep"), this);
    auto *again = new QPushButton(tr("Roll Again"), this);
    keep->setDefault(true);
    keep->setMinimumHeight(34);
    again->setMinimumHeight(34);
    buttons->addStretch();
    buttons->addWidget(keep);
    buttons->addWidget(again);
    buttons->addStretch();
    layout->addLayout(buttons);

    connect(keep, &QPushButton::clicked, session, &GameSession::keepRoll);
    connect(again, &QPushButton::clicked, session, &GameSession::reroll);
}

// ------------------------------------------------------ Business Center ---

SwapDialog::SwapDialog(GameSession *session, QWidget *parent)
    : QDialog(parent, Qt::Dialog | Qt::CustomizeWindowHint | Qt::WindowTitleHint)
    , m_session(session)
{
    setWindowTitle(tr("Business Center"));
    setModal(true);
    setFixedWidth(640);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(14);

    layout->addWidget(titleLabel(tr("Business Center"), this));
    auto *explanation = new QLabel(tr("Swap one of your establishments for an opponent's one. "
                                      "Purple cards and landmarks cannot be swapped."), this);
    explanation->setWordWrap(true);
    explanation->setForegroundRole(QPalette::PlaceholderText);
    layout->addWidget(explanation);

    // Opponents, as a segmented control.
    auto *opponentRow = new QHBoxLayout();
    opponentRow->setSpacing(0);
    auto *group = new QButtonGroup(this);
    group->setExclusive(true);
    const QVector<int> ids = opponents();
    m_opponent = ids.isEmpty() ? -1 : ids.first();
    for (int id : ids) {
        auto *button = new QPushButton(session->players()[id].name, this);
        button->setCheckable(true);
        button->setChecked(id == m_opponent);
        group->addButton(button, id);
        opponentRow->addWidget(button);
    }
    connect(group, &QButtonGroup::idClicked, this, [this](int id) {
        m_opponent = id;
        m_take.reset();
        refill();
    });
    layout->addLayout(opponentRow);

    auto makeRow = [&](const QString& heading) {
        auto *label = new QLabel(heading, this);
        tablestyle::setTitleFont(label, 14);
        layout->addWidget(label);
        auto *area = new QScrollArea(this);
        area->setWidgetResizable(true);
        area->setFrameShape(QFrame::NoFrame);
        area->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        area->setFixedHeight(cardface::cardSize(cardface::Style::Compact).height()
                             + 2 * cardface::margin(cardface::Style::Compact) + 18);
        auto *content = new QWidget(area);
        auto *row = new QHBoxLayout(content);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(0);
        area->setWidget(content);
        layout->addWidget(area);
        return row;
    };
    m_giveRow = makeRow(tr("You give"));
    m_takeRow = makeRow(tr("You take"));

    auto *buttons = new QHBoxLayout();
    auto *decline = new QPushButton(tr("Don't Swap"), this);
    m_swap = new QPushButton(tr("Swap"), this);
    m_swap->setDefault(true);
    decline->setMinimumHeight(34);
    m_swap->setMinimumHeight(34);
    buttons->addWidget(decline);
    buttons->addStretch();
    buttons->addWidget(m_swap);
    layout->addLayout(buttons);

    connect(decline, &QPushButton::clicked, session, &GameSession::declineSwap);
    connect(m_swap, &QPushButton::clicked, this, [this]() {
        if (const auto chosen = choice()) {
            m_session->swap(*chosen);
        }
    });
    // Esc declines, as the Mac's cancel action.
    connect(new QShortcut(QKeySequence::Cancel, this), &QShortcut::activated, decline, &QPushButton::click);

    refill();
}

QVector<int> SwapDialog::opponents() const
{
    QVector<int> ids;
    for (const auto& swap : m_session->swapChoices()) {
        if (!ids.contains(swap.opponent)) {
            ids.push_back(swap.opponent);
        }
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}

QVector<CardId> SwapDialog::giveOptions() const
{
    QVector<CardId> cards;
    for (const auto& swap : m_session->swapChoices()) {
        if (swap.opponent == m_opponent && !cards.contains(swap.give)) {
            cards.push_back(swap.give);
        }
    }
    std::sort(cards.begin(), cards.end());
    return cards;
}

QVector<CardId> SwapDialog::takeOptions() const
{
    QVector<CardId> cards;
    for (const auto& swap : m_session->swapChoices()) {
        if (swap.opponent == m_opponent && (!m_give || swap.give == *m_give) && !cards.contains(swap.take)) {
            cards.push_back(swap.take);
        }
    }
    std::sort(cards.begin(), cards.end());
    return cards;
}

std::optional<GameSession::SwapChoice> SwapDialog::choice() const
{
    if (m_opponent < 0 || !m_give || !m_take) {
        return std::nullopt;
    }
    const GameSession::SwapChoice chosen{ m_opponent, *m_give, *m_take };
    return m_session->swapChoices().contains(chosen) ? std::optional(chosen) : std::nullopt;
}

void SwapDialog::refill()
{
    // A new card to give can rule out the card to take.
    if (m_give && !giveOptions().contains(*m_give)) {
        m_give.reset();
    }
    if (m_take && !takeOptions().contains(*m_take)) {
        m_take.reset();
    }
    fillRow(m_giveRow, giveOptions(), m_session->activePlayer(), m_give);
    fillRow(m_takeRow, takeOptions(), m_opponent, m_take);
    m_swap->setEnabled(choice().has_value());
}

void SwapDialog::fillRow(QHBoxLayout *row, const QVector<CardId>& cards, int owner, std::optional<CardId>& selection)
{
    QLayoutItem *item;
    while ((item = row->takeAt(0))) {
        if (QWidget *widget = item->widget()) {
            widget->deleteLater();
        }
        delete item;
    }
    for (CardId id : cards) {
        auto *face = new CardFaceWidget(m_session->card(id), cardface::Style::Compact, row->parentWidget());
        face->setCount(std::max(m_session->count(owner, id), 1));
        face->setSelected(selection == id);
        face->setCursor(Qt::PointingHandCursor);
        connect(face, &CardFaceWidget::clicked, this, [this, &selection](CardId clicked) {
            selection = clicked;
            // Defer: refill deletes the card that sent the click.
            QMetaObject::invokeMethod(this, &SwapDialog::refill, Qt::QueuedConnection);
        });
        row->addWidget(face);
    }
    row->addStretch();
}

// -------------------------------------------------------------- victory ---

VictoryOverlay::VictoryOverlay(GameSession *session, QWidget *parent)
    : QWidget(parent)
    , m_session(session)
{
    parent->installEventFilter(this);
    setGeometry(parent->rect());

    auto *outer = new QVBoxLayout(this);
    outer->addStretch();
    m_panel = new QWidget(this);
    m_panel->setAutoFillBackground(true);
    m_panel->setObjectName(QStringLiteral("victoryPanel"));
    m_panel->setStyleSheet(QStringLiteral("#victoryPanel { border-radius: 20px; background: palette(window); }"));
    auto *shadow = new QGraphicsDropShadowEffect(m_panel);
    shadow->setBlurRadius(40);
    shadow->setOffset(0, 8);
    shadow->setColor(QColor(0, 0, 0, 90));
    m_panel->setGraphicsEffect(shadow);
    outer->addWidget(m_panel, 0, Qt::AlignHCenter);
    outer->addStretch();

    auto *layout = new QVBoxLayout(m_panel);
    layout->setContentsMargins(36, 36, 36, 36);
    layout->setSpacing(18);

    auto *trophy = new QLabel(QStringLiteral("\u2605"), m_panel);
    tablestyle::setTitleFont(trophy, 64);
    trophy->setStyleSheet(QStringLiteral("color: #f5c400;"));
    trophy->setAlignment(Qt::AlignCenter);
    layout->addWidget(trophy);

    m_title = new QLabel(m_panel);
    tablestyle::setTitleFont(m_title, 30);
    m_title->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_title);

    auto *subtitle = new QLabel(tr("All four landmarks are built."), m_panel);
    subtitle->setAlignment(Qt::AlignCenter);
    subtitle->setForegroundRole(QPalette::PlaceholderText);
    layout->addWidget(subtitle);

    m_standings = new QWidget(m_panel);
    new QGridLayout(m_standings);
    layout->addWidget(m_standings, 0, Qt::AlignHCenter);

    auto *buttons = new QHBoxLayout();
    auto *newGame = new QPushButton(tr("New Game"), m_panel);
    m_playAgain = new QPushButton(tr("Play Again"), m_panel);
    m_playAgain->setDefault(true);
    newGame->setMinimumHeight(34);
    m_playAgain->setMinimumHeight(34);
    buttons->addStretch();
    buttons->addWidget(newGame);
    buttons->addWidget(m_playAgain);
    buttons->addStretch();
    layout->addLayout(buttons);

    connect(newGame, &QPushButton::clicked, this, &VictoryOverlay::newGame);
    connect(m_playAgain, &QPushButton::clicked, this, &VictoryOverlay::playAgain);
    for (auto key : { Qt::Key_Return, Qt::Key_Enter }) {
        auto *shortcut = new QShortcut(QKeySequence(key), this);
        shortcut->setContext(Qt::WidgetWithChildrenShortcut);
        connect(shortcut, &QShortcut::activated, m_playAgain, &QPushButton::click);
    }
    hide();
}

void VictoryOverlay::present()
{
    const auto winner = m_session->winner();
    if (winner && *winner < m_session->players().size()) {
        m_title->setText(tr("%1 wins!").arg(m_session->players()[*winner].name));
    }

    // Standings: the winner, then by landmarks and coins.
    QVector<GameSession::Player> standings = m_session->players();
    std::stable_sort(standings.begin(), standings.end(), [&](const auto& a, const auto& b) {
        const auto key = [&](const GameSession::Player& p) {
            return std::make_tuple(winner == p.id ? 1 : 0, m_session->landmarksBuilt(p.id), m_session->coins(p.id));
        };
        return key(a) > key(b);
    });

    delete m_standings->layout();
    for (QWidget *child : m_standings->findChildren<QWidget *>(Qt::FindDirectChildrenOnly)) {
        delete child;
    }
    auto *grid = new QGridLayout(m_standings);
    grid->setHorizontalSpacing(24);
    grid->setVerticalSpacing(8);
    grid->setContentsMargins(16, 12, 16, 12);
    const QStringList headings{ tr("Player"), tr("Landmarks"), tr("Coins") };
    for (int column = 0; column < headings.size(); ++column) {
        auto *heading = new QLabel(headings[column], m_standings);
        tablestyle::setCaptionFont(heading);
        heading->setForegroundRole(QPalette::PlaceholderText);
        grid->addWidget(heading, 0, column);
    }
    for (int row = 0; row < standings.size(); ++row) {
        const auto& player = standings[row];
        auto *name = new QLabel(player.name, m_standings);
        if (winner == player.id) {
            QFont f = name->font();
            f.setBold(true);
            name->setFont(f);
        }
        grid->addWidget(name, row + 1, 0);
        grid->addWidget(new QLabel(QStringLiteral("%1 / %2").arg(m_session->landmarksBuilt(player.id)).arg(cbcg::kLandmarks.size()), m_standings), row + 1, 1);
        grid->addWidget(new QLabel(GameSession::coinsText(m_session->coins(player.id)), m_standings), row + 1, 2);
    }

    // At a client the host decides whether to play again.
    m_playAgain->setVisible(m_session->role() != GameSession::Role::Client);

    setGeometry(parentWidget()->rect());
    raise();
    show();
    m_playAgain->setFocus();

    auto *fade = new QGraphicsOpacityEffect(this);
    setGraphicsEffect(fade);
    auto *animation = new QPropertyAnimation(fade, "opacity", this);
    animation->setDuration(300);
    animation->setStartValue(0.0);
    animation->setEndValue(1.0);
    animation->setEasingCurve(QEasingCurve::InOutQuad);
    // The panel's own shadow effect cannot nest in the fade; drop the fade at the end.
    connect(animation, &QPropertyAnimation::finished, this, [this]() { setGraphicsEffect(nullptr); });
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

void VictoryOverlay::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), QColor(0, 0, 0, 90));
}

bool VictoryOverlay::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == parentWidget() && event->type() == QEvent::Resize) {
        setGeometry(parentWidget()->rect());
    }
    return QWidget::eventFilter(watched, event);
}
