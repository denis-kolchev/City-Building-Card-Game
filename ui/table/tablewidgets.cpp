#include "tablewidgets.h"

#include "../flowlayout.h"
#include "tablestyle.h"

#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRandomGenerator>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QVariantAnimation>

#include <numeric>

// ----------------------------------------------------------------- dice ---

DiceWidget::DiceWidget(int size, QWidget *parent)
    : QWidget(parent)
    , m_size(size)
    , m_timer(new QTimer(this))
{
    m_timer->setInterval(60);
    connect(m_timer, &QTimer::timeout, this, [this]() {
        auto *random = QRandomGenerator::global();
        if (++m_step <= 6) {
            for (int i = 0; i < m_shown.size(); ++i) {
                m_shown[i] = random->bounded(1, 7);
                m_angles[i] = random->generateDouble() * 50.0 - 25.0;
            }
        } else {
            m_timer->stop();
            m_shown = m_target;
            m_angles.fill(0, m_shown.size());
            updateGeometry();
        }
        update();
    });
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    setAccessibleName(tr("Dice"));
}

void DiceWidget::setDice(const QVector<int>& dice, bool tumble)
{
    m_target = dice;
    if (tumble && !dice.isEmpty()) {
        m_step = 0;
        m_shown = dice;
        m_angles.fill(0, dice.size());
        m_timer->start();
    } else if (!m_timer->isActive()) {
        m_shown = dice;
        m_angles.fill(0, dice.size());
    }
    setAccessibleDescription(dice.isEmpty() ? tr("No roll yet")
                                            : QString::number(std::accumulate(dice.begin(), dice.end(), 0)));
    updateGeometry();
    update();
}

QSize DiceWidget::sizeHint() const
{
    const int count = std::max(int(m_shown.size()), 1);
    const int width = count * m_size + (count - 1) * m_size / 4;
    return QSize(width + 8, m_size + 8);
}

void DiceWidget::paintDie(QPainter& p, const QRectF& rect, int value)
{
    static const QHash<int, QVector<QPointF>> pips = {
        { 1, { { 0.5, 0.5 } } },
        { 2, { { 0.27, 0.27 }, { 0.73, 0.73 } } },
        { 3, { { 0.27, 0.27 }, { 0.5, 0.5 }, { 0.73, 0.73 } } },
        { 4, { { 0.27, 0.27 }, { 0.73, 0.27 }, { 0.27, 0.73 }, { 0.73, 0.73 } } },
        { 5, { { 0.27, 0.27 }, { 0.73, 0.27 }, { 0.5, 0.5 }, { 0.27, 0.73 }, { 0.73, 0.73 } } },
        { 6, { { 0.27, 0.25 }, { 0.73, 0.25 }, { 0.27, 0.5 }, { 0.73, 0.5 }, { 0.27, 0.75 }, { 0.73, 0.75 } } },
    };

    const qreal size = rect.width();
    const qreal radius = size * 0.2;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 40));
    p.drawRoundedRect(rect.translated(0, 1.5), radius, radius);
    p.setBrush(Qt::white);
    p.setPen(QPen(QColor(0, 0, 0, 38), 1));
    p.drawRoundedRect(rect.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);

    if (value == 0) {
        QFont f = p.font();
        f.setPixelSize(qRound(size * 0.5));
        f.setBold(true);
        p.setFont(f);
        p.setPen(QColor(0, 0, 0, 64));
        p.drawText(rect, Qt::AlignCenter, QStringLiteral("?"));
    }
    p.setPen(Qt::NoPen);
    p.setBrush(value == 1 ? QColor(220, 30, 30) : Qt::black);
    const qreal pip = size * 0.18;
    for (const QPointF& at : pips.value(value)) {
        p.drawEllipse(QPointF(rect.left() + at.x() * size, rect.top() + at.y() * size), pip / 2, pip / 2);
    }
    p.restore();
}

void DiceWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QVector<int> values = m_shown.isEmpty() ? QVector<int>{ 0 } : m_shown;
    qreal x = 4;
    for (int i = 0; i < values.size(); ++i) {
        const QRectF die(x, 4, m_size, m_size);
        p.save();
        p.translate(die.center());
        p.rotate(i < m_angles.size() ? m_angles[i] : 0);
        p.translate(-die.center());
        paintDie(p, die, values[i]);
        p.restore();
        x += m_size * 1.25;
    }
}

// ---------------------------------------------------------------- coins ---

CoinLabel::CoinLabel(QWidget *parent)
    : QWidget(parent)
    , m_animation(new QVariantAnimation(this))
{
    m_animation->setDuration(400);
    m_animation->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_shown = value.toReal();
        update();
    });
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

void CoinLabel::setCoins(int coins, bool animate)
{
    if (coins == m_coins && !m_animation->state()) {
        return;
    }
    const int from = m_coins;
    m_coins = coins;
    setAccessibleName(GameSession::coinsText(coins));
    m_animation->stop();
    if (animate) {
        m_animation->setStartValue(qreal(from));
        m_animation->setEndValue(qreal(coins));
        m_animation->start();
    } else {
        m_shown = coins;
    }
    updateGeometry();
    update();
}

void CoinLabel::setScale(qreal scale)
{
    if (qFuzzyCompare(m_scale, scale)) {
        return;
    }
    m_scale = scale;
    updateGeometry();
    update();
}

QFont CoinLabel::numberFont() const
{
    QFont f = font();
    f.setPixelSize(tablestyle::scaledFont(17, m_scale));
    f.setBold(true);
    return f;
}

QSize CoinLabel::sizeHint() const
{
    const int text = QFontMetrics(numberFont()).horizontalAdvance(QStringLiteral("888"));
    return QSize(text + tablestyle::scaled(20 + 22, m_scale), tablestyle::scaled(30, m_scale));
}

void CoinLabel::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF capsule = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 204, 0, 52));
    p.drawRoundedRect(capsule, capsule.height() / 2, capsule.height() / 2);

    p.setFont(numberFont());
    p.setPen(palette().color(QPalette::WindowText));
    const QString text = QString::number(qRound(m_shown));
    const qreal coin = 16 * m_scale;
    const qreal padding = 10 * m_scale;
    const QRectF textRect(padding, 0, width() - padding - coin - 14 * m_scale, height());
    p.drawText(textRect, Qt::AlignRight | Qt::AlignVCenter, text);
    cardface::drawCoin(p, QRectF(width() - padding - coin, (height() - coin) / 2, coin, coin));
}

// --------------------------------------------------------------- market ---

MarketWidget::MarketWidget(GameSession *session, QWidget *parent)
    : QFrame(parent)
    , m_session(session)
{
    auto *layout = new QVBoxLayout(this);

    m_title = new QLabel(tr("Market"), this);
    layout->addWidget(m_title);

    auto *cards = new QWidget(this);
    m_flow = new FlowLayout(cards, 0, 0, 0);
    layout->addWidget(cards);
    applyScale();
}

void MarketWidget::setScale(qreal scale)
{
    if (!qFuzzyCompare(m_scale, scale)) {
        m_scale = scale;
        applyScale();
    }
}

void MarketWidget::applyScale()
{
    layout()->setContentsMargins(tablestyle::scaled(16, m_scale), tablestyle::scaled(14, m_scale),
                                 tablestyle::scaled(16, m_scale), tablestyle::scaled(14, m_scale));
    layout()->setSpacing(tablestyle::scaled(6, m_scale));
    tablestyle::setTitleFont(m_title, tablestyle::scaledFont(20, m_scale));
    for (auto it = m_cards.begin(); it != m_cards.end(); ++it) {
        CardFaceWidget *card = it.value();
        card->setScale(m_scale);
        card->parentWidget()->layout()->setContentsMargins(0, 0, 0, tablestyle::scaled(6, m_scale));
        tablestyle::setCaptionFont(m_left.value(it.key()), m_scale);
    }
}

void MarketWidget::rebuild()
{
    QLayoutItem *item;
    while ((item = m_flow->takeAt(0))) {
        delete item->widget();
        delete item;
    }
    m_cards.clear();
    m_left.clear();

    for (const cbcg::CardInfo& info : cbcg::kCards) {
        if (cbcg::isLandmark(info.id)) {
            continue;
        }
        auto *cell = new QWidget();
        auto *column = new QVBoxLayout(cell);
        column->setContentsMargins(0, 0, 0, 6);
        column->setSpacing(0);

        auto *card = new CardFaceWidget(m_session->card(info.id), cardface::Style::Full, cell);
        connect(card, &CardFaceWidget::buildRequested, m_session, &GameSession::buy);
        column->addWidget(card, 0, Qt::AlignHCenter);

        auto *left = new QLabel(cell);
        left->setAlignment(Qt::AlignCenter);
        tablestyle::setCaptionFont(left);
        column->addWidget(left);

        m_flow->addWidget(cell);
        m_cards.insert(info.id, card);
        m_left.insert(info.id, left);
    }
    applyScale();
    refresh();
}

void MarketWidget::refresh()
{
    for (auto it = m_cards.begin(); it != m_cards.end(); ++it) {
        const int left = m_session->isPlaying() ? m_session->supply(it.key()) : 0;
        it.value()->setFaded(left == 0);
        it.value()->setBuildable(m_session->canBuy(it.key()));
        QLabel *label = m_left.value(it.key());
        label->setText(tr("%1 left").arg(left));
        label->setStyleSheet(left == 0 ? QStringLiteral("color: #d63a33;") : QString());
        if (left != 0) {
            label->setForegroundRole(QPalette::PlaceholderText);
        }
    }
}

void MarketWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(tablestyle::secondaryBackground(palette()));
    p.drawRoundedRect(QRectF(rect()), 14, 14);
}

// ---------------------------------------------------------- player table ---

PlayerBoardWidget::PlayerBoardWidget(GameSession *session, int player, QWidget *parent)
    : QFrame(parent)
    , m_session(session)
    , m_player(player)
{
    auto *layout = new QVBoxLayout(this);

    // Header.
    auto *header = new QHBoxLayout();
    m_header = header;
    m_icon = new QLabel(this);
    header->addWidget(m_icon);
    auto *names = new QVBoxLayout();
    names->setSpacing(1);
    m_name = new QLabel(this);
    m_caption = new QLabel(this);
    m_caption->setForegroundRole(QPalette::PlaceholderText);
    names->addWidget(m_name);
    names->addWidget(m_caption);
    header->addLayout(names);
    header->addStretch();
    m_coins = new CoinLabel(this);
    header->addWidget(m_coins);
    layout->addLayout(header);

    // The four landmarks, built or not.
    auto *landmarks = new QHBoxLayout();
    landmarks->setSpacing(0);
    for (CardId id : cbcg::kLandmarks) {
        auto *card = new CardFaceWidget(m_session->card(id), cardface::Style::Compact, this);
        connect(card, &CardFaceWidget::buildRequested, m_session, &GameSession::buy);
        landmarks->addWidget(card);
        m_landmarks.insert(id, card);
    }
    landmarks->addStretch();
    layout->addLayout(landmarks);

    // The establishments.
    m_establishmentArea = new QWidget(this);
    m_flow = new FlowLayout(m_establishmentArea, 0, 0, 0);
    layout->addWidget(m_establishmentArea);
    layout->addStretch();

    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    applyScale();
    refresh();
}

void PlayerBoardWidget::setScale(qreal scale)
{
    if (!qFuzzyCompare(m_scale, scale)) {
        m_scale = scale;
        applyScale();
        if (m_session->isPlaying() && m_player < m_session->players().size()) {
            refreshHeader();
        }
    }
}

/// The player's icon; its marks need some room.
int PlayerBoardWidget::iconSize() const
{
    return qMax(16, tablestyle::scaled(28, m_scale));
}

void PlayerBoardWidget::applyScale()
{
    const int margin = tablestyle::scaled(12, m_scale);
    layout()->setContentsMargins(margin, margin, margin, margin);
    layout()->setSpacing(tablestyle::scaled(6, m_scale));
    m_header->setSpacing(tablestyle::scaled(10, m_scale));
    m_icon->setFixedSize(iconSize(), iconSize());
    tablestyle::setTitleFont(m_name, tablestyle::scaledFont(15, m_scale));
    tablestyle::setCaptionFont(m_caption, m_scale);
    m_coins->setScale(m_scale);
    for (CardFaceWidget *card : std::as_const(m_landmarks)) {
        card->setScale(m_scale);
    }
    for (CardFaceWidget *card : std::as_const(m_establishments)) {
        card->setScale(m_scale);
    }
}

bool PlayerBoardWidget::isActive() const
{
    return m_session->isPlaying() && m_session->activePlayer() == m_player
           && m_session->phase() != cbcg::Phase::GameOver;
}

CardFaceWidget *PlayerBoardWidget::card(CardId id) const
{
    if (CardFaceWidget *card = m_establishments.value(id)) {
        return card;
    }
    return m_landmarks.value(id);
}

void PlayerBoardWidget::bounce(CardId id)
{
    if (CardFaceWidget *face = card(id)) {
        face->bounce();
    }
}

void PlayerBoardWidget::refresh()
{
    if (!m_session->isPlaying() || m_player >= m_session->players().size()) {
        return;
    }
    refreshHeader();
    refreshLandmarks();
    refreshEstablishments();
    if (m_wasActive != isActive()) {
        m_wasActive = isActive();
        update();
    }
}

void PlayerBoardWidget::refreshHeader()
{
    const GameSession::Player& player = m_session->players()[m_player];
    const bool active = isActive();
    m_name->setText(player.name);

    const QString landmarks = tr("Landmarks: %1 of %2").arg(m_session->landmarksBuilt(m_player)).arg(cbcg::kLandmarks.size());
    m_caption->setText(player.bot ? QStringLiteral("%1 \u00b7 %2").arg(GameSession::botName(*player.bot), landmarks)
                                  : landmarks);

    m_icon->setPixmap(tablestyle::playerIcon(player.isBot(), active, palette(), iconSize(), devicePixelRatioF()));
    m_coins->setCoins(m_session->coins(m_player), isVisible());
}

void PlayerBoardWidget::refreshLandmarks()
{
    const bool active = isActive();
    for (auto it = m_landmarks.begin(); it != m_landmarks.end(); ++it) {
        const bool built = m_session->count(m_player, it.key()) > 0;
        it.value()->setFaded(!built);
        it.value()->setBuildable(active && !built && m_session->canBuy(it.key()));
    }
}

void PlayerBoardWidget::refreshEstablishments()
{
    QVector<CardId> owned;
    for (const cbcg::CardInfo& info : cbcg::kCards) {
        if (!cbcg::isLandmark(info.id) && m_session->count(m_player, info.id) > 0) {
            owned.push_back(info.id);
        }
    }

    if (owned != m_shownOrder) {
        // A card bought this turn keeps its place hidden until it flies in.
        QLayoutItem *item;
        while ((item = m_flow->takeAt(0))) {
            delete item;
        }
        for (auto it = m_establishments.begin(); it != m_establishments.end();) {
            if (!owned.contains(it.key())) {
                delete it.value();
                it = m_establishments.erase(it);
            } else {
                ++it;
            }
        }
        for (CardId id : owned) {
            CardFaceWidget *&face = m_establishments[id];
            if (!face) {
                face = new CardFaceWidget(m_session->card(id), cardface::Style::Compact, m_establishmentArea);
                face->setScale(m_scale);
            }
            m_flow->addWidget(face);
            face->show();
        }
        m_shownOrder = owned;
        m_flow->invalidate();
        updateGeometry();
        emit cardsChanged();
    }

    for (CardId id : owned) {
        CardFaceWidget *face = m_establishments.value(id);
        const int shown = m_session->shownCount(id, m_player);
        face->setCount(std::max(shown, 1));
        face->setGhost(shown == 0);
        face->setActivated(m_session->isActivated(id, m_player));
    }
}

void PlayerBoardWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool active = isActive();
    const QColor accent = palette().color(QPalette::Highlight);
    QColor fill = accent;
    fill.setAlphaF(0.08f);
    QColor stroke = palette().color(QPalette::WindowText);
    stroke.setAlphaF(0.25f);
    const qreal width = active ? 2 : 1;
    const QRectF frame = QRectF(rect()).adjusted(width / 2, width / 2, -width / 2, -width / 2);
    p.setBrush(active ? fill : Qt::transparent);
    p.setPen(QPen(active ? accent : stroke, width));
    p.drawRoundedRect(frame, 14, 14);
}

// ----------------------------------------------------------- turn panel ---

namespace {

/// A small spinning arc, as the Mac's ProgressView.
class Spinner : public QWidget
{
public:
    explicit Spinner(QWidget *parent)
        : QWidget(parent)
    {
        setFixedSize(16, 16);
        auto *timer = new QTimer(this);
        timer->setInterval(30);
        connect(timer, &QTimer::timeout, this, [this]() {
            m_angle = (m_angle + 12) % 360;
            update();
        });
        timer->start();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QColor color = palette().color(QPalette::WindowText);
        color.setAlphaF(0.6f);
        p.setPen(QPen(color, 2, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(QRectF(rect()).adjusted(2, 2, -2, -2), -m_angle * 16, 270 * 16);
    }

private:
    int m_angle = 0;
};

QWidget *page(QWidget *parent, QLayout *layout)
{
    auto *widget = new QWidget(parent);
    layout->setContentsMargins(0, 0, 0, 0);
    widget->setLayout(layout);
    return widget;
}

} // namespace

TurnPanel::TurnPanel(GameSession *session, QWidget *parent)
    : QFrame(parent)
    , m_session(session)
{
    setAutoFillBackground(true);
    QPalette panelPalette = palette();
    panelPalette.setColor(QPalette::Window, tablestyle::secondaryBackground(palette()));
    setPalette(panelPalette);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(16);

    // Whose turn.
    auto *turn = new QVBoxLayout();
    turn->setSpacing(2);
    m_turnCaption = new QLabel(tr("Turn"), this);
    tablestyle::setCaptionFont(m_turnCaption);
    m_turnCaption->setForegroundRole(QPalette::PlaceholderText);
    m_activeName = new QLabel(this);
    tablestyle::setTitleFont(m_activeName, 22);
    m_activeBot = new QLabel(this);
    tablestyle::setCaptionFont(m_activeBot);
    m_activeBot->setForegroundRole(QPalette::PlaceholderText);
    turn->addWidget(m_turnCaption);
    turn->addWidget(m_activeName);
    turn->addWidget(m_activeBot);
    layout->addLayout(turn);

    // The dice.
    auto *diceRow = new QHBoxLayout();
    m_dice = new DiceWidget(52, this);
    m_total = new QLabel(this);
    tablestyle::setTitleFont(m_total, 28, QFont::Black);
    diceRow->addWidget(m_dice);
    diceRow->addStretch();
    diceRow->addWidget(m_total);
    layout->addLayout(diceRow);

    // What can be done now.
    m_actions = new QStackedWidget(this);

    auto *rollLayout = new QVBoxLayout();
    rollLayout->setSpacing(8);
    m_rollOne = new QPushButton(tr("Roll 1 Die"), this);
    m_rollTwo = new QPushButton(tr("Roll 2 Dice"), this);
    for (QPushButton *button : { m_rollOne, m_rollTwo }) {
        button->setMinimumHeight(34);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }
    m_rollOne->setDefault(true);
    m_rollOne->setToolTip(tr("Shortcut: 1"));
    m_rollTwo->setToolTip(tr("Shortcut: 2"));
    m_rollHint = new QLabel(tr("Two dice need the Railway Station."), this);
    tablestyle::setCaptionFont(m_rollHint);
    m_rollHint->setForegroundRole(QPalette::PlaceholderText);
    rollLayout->addWidget(m_rollOne);
    rollLayout->addWidget(m_rollTwo);
    rollLayout->addWidget(m_rollHint);
    rollLayout->addStretch();
    m_actions->addWidget(page(m_actions, rollLayout));

    auto *textLayout = new QVBoxLayout();
    m_phaseText = new QLabel(this);
    m_phaseText->setWordWrap(true);
    m_phaseText->setForegroundRole(QPalette::PlaceholderText);
    textLayout->addWidget(m_phaseText);
    textLayout->addStretch();
    m_actions->addWidget(page(m_actions, textLayout));

    auto *buildLayout = new QVBoxLayout();
    buildLayout->setSpacing(8);
    m_buildHint = new QLabel(this);
    m_buildHint->setWordWrap(true);
    m_buildHint->setForegroundRole(QPalette::PlaceholderText);
    m_buildNothing = new QPushButton(tr("Build Nothing"), this);
    m_buildNothing->setMinimumHeight(34);
    m_buildNothing->setDefault(true);
    m_buildNothing->setToolTip(tr("Shortcut: %1").arg(QKeySequence(Qt::CTRL | Qt::Key_Return).toString(QKeySequence::NativeText)));
    buildLayout->addWidget(m_buildHint);
    buildLayout->addWidget(m_buildNothing);
    buildLayout->addStretch();
    m_actions->addWidget(page(m_actions, buildLayout));

    auto *botLayout = new QHBoxLayout();
    botLayout->setSpacing(8);
    botLayout->addWidget(new Spinner(this));
    m_botText = new QLabel(this);
    m_botText->setForegroundRole(QPalette::PlaceholderText);
    botLayout->addWidget(m_botText, 1);
    auto *botPage = new QVBoxLayout();
    botPage->addLayout(botLayout);
    botPage->addStretch();
    m_actions->addWidget(page(m_actions, botPage));

    m_actions->addWidget(new QWidget(m_actions)); // game over: nothing
    m_actions->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    m_actions->setFixedHeight(110);
    layout->addWidget(m_actions);

    m_notice = new QLabel(this);
    m_notice->setWordWrap(true);
    m_notice->setStyleSheet(QStringLiteral("color: #d63a33;"));
    layout->addWidget(m_notice);

    auto *divider = new QFrame(this);
    divider->setFrameShape(QFrame::HLine);
    divider->setFrameShadow(QFrame::Plain);
    divider->setForegroundRole(QPalette::Mid);
    layout->addWidget(divider);

    auto *events = new QLabel(tr("Events"), this);
    tablestyle::setTitleFont(events, 14);
    layout->addWidget(events);

    m_log = new QListWidget(this);
    m_log->setFrameShape(QFrame::NoFrame);
    m_log->setWordWrap(true);
    m_log->setSelectionMode(QAbstractItemView::NoSelection);
    m_log->setFocusPolicy(Qt::NoFocus);
    m_log->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_log->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_log->viewport()->setAutoFillBackground(false);
    m_log->setStyleSheet(QStringLiteral("QListWidget { background: transparent; } QListWidget::item { padding: 1px 0; }"));
    layout->addWidget(m_log, 1);

    connect(m_rollOne, &QPushButton::clicked, this, [this]() { m_session->rollDice(1); });
    connect(m_rollTwo, &QPushButton::clicked, this, [this]() { m_session->rollDice(2); });
    connect(m_buildNothing, &QPushButton::clicked, m_session, &GameSession::pass);
}

void TurnPanel::rollOne()
{
    if (m_actions->currentIndex() == 0 && m_rollOne->isEnabled()) {
        m_rollOne->click();
    }
}

void TurnPanel::rollTwo()
{
    if (m_actions->currentIndex() == 0 && m_rollTwo->isEnabled()) {
        m_rollTwo->click();
    }
}

void TurnPanel::buildNothing()
{
    if (m_actions->currentIndex() == 2) {
        m_buildNothing->click();
    }
}

void TurnPanel::tumbleDice()
{
    m_dice->setDice(m_session->dice(), true);
}

void TurnPanel::refresh()
{
    if (!m_session->isPlaying()) {
        return;
    }

    const GameSession::Player *active = m_session->active();
    const bool over = m_session->phase() == cbcg::Phase::GameOver;
    m_activeName->setText(active ? active->name : QString());
    m_activeBot->setVisible(active && active->bot);
    if (active && active->bot) {
        m_activeBot->setText(QStringLiteral("\u2699 %1").arg(GameSession::botName(*active->bot)));
    }

    m_dice->setDice(m_session->dice(), false);
    m_total->setText(m_session->dice().isEmpty() ? QString() : QStringLiteral("= %1").arg(m_session->diceTotal()));

    if (active && !active->isLocal() && !over) {
        // A bot's turn, or a person's at another computer: nothing to press, only to watch.
        m_botText->setText(active->isBot() && m_session->isBotThinking()
                               ? tr("%1 is thinking\u2026").arg(active->name)
                               : tr("%1 is making a move\u2026").arg(active->name));
        m_actions->setCurrentIndex(3);
    } else {
        switch (m_session->phase()) {
        case cbcg::Phase::Roll:
            m_rollTwo->setEnabled(m_session->canRollTwo());
            m_rollHint->setVisible(!m_session->canRollTwo());
            m_actions->setCurrentIndex(0);
            break;
        case cbcg::Phase::RerollDecision:
            m_phaseText->setText(tr("Radio Tower: keep the roll or roll again."));
            m_actions->setCurrentIndex(1);
            break;
        case cbcg::Phase::BusinessSwap:
            m_phaseText->setText(tr("Business Center: choose cards to swap."));
            m_actions->setCurrentIndex(1);
            break;
        case cbcg::Phase::Build:
            m_buildHint->setText(m_session->anyBuyable()
                                     ? tr("Click a card in the market or a landmark on your table to build it.")
                                     : tr("Not enough coins to build anything."));
            m_actions->setCurrentIndex(2);
            break;
        case cbcg::Phase::GameOver:
            m_actions->setCurrentIndex(4);
            break;
        }
    }

    m_notice->setVisible(!m_session->notice().isEmpty());
    m_notice->setText(QStringLiteral("\u26a0 %1").arg(m_session->notice()));
}

void TurnPanel::clearLog()
{
    m_log->clear();
}

void TurnPanel::appendLog(const GameSession::LogEntry& entry)
{
    using Style = GameSession::LogEntry::Style;

    auto *item = new QListWidgetItem(entry.text, m_log);
    QFont f = m_log->font();
    f.setPixelSize(13);
    switch (entry.style) {
    case Style::Turn:
        f.setBold(true);
        if (m_log->count() > 1) {
            item->setText(QStringLiteral("\n") + entry.text);
        }
        break;
    case Style::Win:
        f.setBold(true);
        item->setForeground(QColor(240, 140, 0));
        break;
    case Style::Warning:
        item->setForeground(QColor(214, 58, 51));
        break;
    case Style::Income:
        item->setForeground(QColor(40, 160, 70));
        break;
    case Style::Payment:
        item->setForeground(QColor(220, 60, 120));
        break;
    case Style::Dice:
    case Style::Build:
    case Style::Swap:
        break;
    }
    item->setFont(f);
    m_log->scrollToBottom();
}
