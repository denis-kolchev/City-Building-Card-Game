#include "cardface.h"

#include "../../logic/gamesession.h"

#include <QApplication>
#include <QCache>
#include <QDialog>
#include <QFontMetricsF>
#include <QHBoxLayout>
#include <QHash>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScreen>
#include <QVBoxLayout>
#include <QVariantAnimation>

namespace cardface {

namespace {

constexpr QColor kWhite(255, 255, 255);

QFont font(qreal pixelSize, int weight)
{
    QFont f = QApplication::font();
    f.setPixelSize(qMax(1, qRound(pixelSize)));
    f.setWeight(QFont::Weight(weight));
    return f;
}

/// The symbol of the card's type; plain Unicode symbols that every desktop
/// font set has, so Windows and Linux show the same marks as macOS.
QString symbol(CardId id)
{
    switch (cbcg::cardInfo(id).type) {
    case cbcg::CardType::Agricultural: return QStringLiteral("\u2618"); // shamrock
    case cbcg::CardType::Farm: return QStringLiteral("\u2658");         // horse
    case cbcg::CardType::Shop: return QStringLiteral("\u2302");         // house
    case cbcg::CardType::Dining: return QStringLiteral("\u2615");       // hot beverage
    case cbcg::CardType::Mining: return QStringLiteral("\u2699");       // gear
    case cbcg::CardType::Production: return QStringLiteral("\u2692");   // hammer and pick
    case cbcg::CardType::Fruit: return QStringLiteral("\u2766");        // floral heart
    case cbcg::CardType::Major: return QStringLiteral("\u2605");        // star
    case cbcg::CardType::Landmark: return QStringLiteral("\u2605");
    }
    return {};
}

/// The card's art, square and scaled to fill.
QImage picture(const QString& path, int side, qreal dpr)
{
    static QHash<QString, QImage> originals;
    auto it = originals.find(path);
    if (it == originals.end()) {
        it = originals.insert(path, QImage(path));
    }
    const QImage& original = it.value();
    if (original.isNull()) {
        return {};
    }
    const int pixels = qRound(side * dpr);
    QImage scaled = original.scaled(pixels, pixels, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    scaled = scaled.copy((scaled.width() - pixels) / 2, (scaled.height() - pixels) / 2, pixels, pixels);
    scaled.setDevicePixelRatio(dpr);
    return scaled;
}

/// Draws the text in the rectangle on one line, shrinking it down to
/// `minimumScale` and then eliding it.
void drawFittedLine(QPainter& p, const QRectF& rect, const QString& text, QFont f, qreal minimumScale,
                    Qt::Alignment alignment)
{
    const qreal size = f.pixelSize();
    for (qreal scale = 1.0; scale >= minimumScale - 0.001; scale -= 0.05) {
        f.setPixelSize(qMax(1, qRound(size * scale)));
        if (QFontMetricsF(f).horizontalAdvance(text) <= rect.width()) {
            break;
        }
    }
    p.setFont(f);
    p.drawText(rect, alignment, QFontMetricsF(f).elidedText(text, Qt::ElideRight, rect.width()));
}

/// Grey and 55% opaque, as SwiftUI's saturation(0).opacity(0.55).
void fade(QImage& image)
{
    for (int y = 0; y < image.height(); ++y) {
        auto *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const QRgb c = line[x];
            const int gray = (qRed(c) * 299 + qGreen(c) * 587 + qBlue(c) * 114) / 1000;
            const int a = qAlpha(c);
            line[x] = qRgba(gray * 55 / 100, gray * 55 / 100, gray * 55 / 100, a * 55 / 100);
        }
    }
}

QString lookKey(const Look& look, qreal dpr)
{
    return QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8|%9")
        .arg(cbcg::index(look.card->id()))
        .arg(int(look.style))
        .arg(look.count)
        .arg(look.badge)
        .arg(look.faded)
        .arg(look.activated)
        .arg(dpr)
        .arg(look.card->title())
        .arg(look.scale);
}

} // namespace

QSize cardSize(Style style)
{
    return style == Style::Full ? QSize(128, 250) : QSize(96, 150);
}

int margin(Style style)
{
    return style == Style::Full ? 10 : 13;
}

QColor tint(CardId id)
{
    switch (cbcg::cardInfo(id).color) {
    case cbcg::CardColor::Red: return QColor::fromRgbF(0.84f, 0.22f, 0.20f);
    case cbcg::CardColor::Green: return QColor::fromRgbF(0.20f, 0.62f, 0.30f);
    case cbcg::CardColor::Blue: return QColor::fromRgbF(0.16f, 0.45f, 0.82f);
    case cbcg::CardColor::Purple: return QColor::fromRgbF(0.52f, 0.28f, 0.70f);
    case cbcg::CardColor::Landmark: break;
    }
    return QColor::fromRgbF(0.85f, 0.58f, 0.12f);
}

QString whenText(CardId id)
{
    switch (cbcg::cardInfo(id).color) {
    case cbcg::CardColor::Blue: return QApplication::translate("CardFace", "Anyone's turn");
    case cbcg::CardColor::Green:
    case cbcg::CardColor::Purple: return QApplication::translate("CardFace", "Your turn");
    case cbcg::CardColor::Red: return QApplication::translate("CardFace", "Others' turns");
    case cbcg::CardColor::Landmark: break;
    }
    return QApplication::translate("CardFace", "Landmark");
}

QString rollText(CardId id)
{
    const auto& info = cbcg::cardInfo(id);
    if (cbcg::isLandmark(id)) {
        return QStringLiteral("\u2605");
    }
    return info.rollMin == info.rollMax ? QString::number(info.rollMin)
                                        : QStringLiteral("%1\u2013%2").arg(info.rollMin).arg(info.rollMax);
}

void drawCoin(QPainter& painter, const QRectF& rect)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    QRadialGradient gradient(rect.center() - QPointF(rect.width() * 0.2, rect.height() * 0.2), rect.width() * 0.7);
    gradient.setColorAt(0, QColor(255, 226, 120));
    gradient.setColorAt(1, QColor(222, 160, 30));
    painter.setPen(QPen(QColor(160, 105, 10), qMax<qreal>(1.0, rect.width() / 12)));
    painter.setBrush(gradient);
    painter.drawEllipse(rect.adjusted(0.5, 0.5, -0.5, -0.5));
    painter.setPen(QPen(QColor(170, 115, 15, 200), qMax<qreal>(0.8, rect.width() / 16)));
    painter.setBrush(Qt::NoBrush);
    const qreal inset = rect.width() * 0.24;
    painter.drawEllipse(rect.adjusted(inset, inset, -inset, -inset));
    painter.restore();
}

QImage render(const Look& look, qreal dpr)
{
    static QCache<QString, QImage> cache(400);
    const QString key = lookKey(look, dpr);
    if (QImage *cached = cache.object(key)) {
        return *cached;
    }

    const bool full = look.style == Style::Full;
    const QSize size = cardSize(look.style);
    const int m = margin(look.style);
    const CardId id = look.card->id();
    const QColor color = tint(id);

    // Drawn at the natural size, scaled to the look's: sharp at any scale.
    const qreal scale = look.scale;
    QImage image(qRound((size.width() + 2 * m) * scale * dpr), qRound((size.height() + 2 * m) * scale * dpr),
                 QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(dpr);
    image.fill(Qt::transparent);

    QPainter p(&image);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    p.scale(scale, scale);

    const QRectF face(m, m, size.width(), size.height());
    const qreal radius = full ? 12 : 9;
    QPainterPath shape;
    shape.addRoundedRect(face, radius, radius);

    // Shadow.
    p.save();
    p.setPen(Qt::NoPen);
    for (int i = 3; i >= 1; --i) {
        p.setBrush(QColor(0, 0, 0, 14));
        p.drawRoundedRect(face.translated(0, 1).adjusted(-i * 0.5, -i * 0.5 + 0.5, i * 0.5, i * 0.5), radius, radius);
    }
    p.restore();

    p.save();
    p.setClipPath(shape);
    p.fillPath(shape, color);

    // Header: the dice, then the symbol and the name.
    qreal y = face.top() + (full ? 5 : 3);
    p.setPen(kWhite);
    const QFont rollFont = font(full ? 17 : 12, QFont::Black);
    const qreal rollHeight = QFontMetricsF(rollFont).height();
    p.setFont(rollFont);
    p.drawText(QRectF(face.left(), y, face.width(), rollHeight), Qt::AlignCenter, rollText(id));
    y += rollHeight + (full ? 1 : 0);

    const QFont nameFont = font(full ? 15 : 10, QFont::Bold);
    const qreal nameHeight = QFontMetricsF(nameFont).height();
    const QString title = symbol(id) + QStringLiteral(" ") + look.card->title();
    drawFittedLine(p, QRectF(face.left() + 5, y, face.width() - 10, nameHeight), title, nameFont, 0.6,
                   Qt::AlignCenter);
    y += nameHeight + (full ? 5 : 3);

    // The picture, square and as wide as the card.
    const QImage art = picture(look.card->imagePath(), size.width(), dpr * scale);
    const QRectF artRect(face.left(), y, face.width(), face.width());
    if (!art.isNull()) {
        p.drawImage(artRect, art);
    } else {
        p.fillRect(artRect, color.darker(115));
    }
    y += face.width();

    // The description.
    if (full) {
        QFont detailsFont = font(10, QFont::Medium);
        const QRectF detailsRect(face.left() + 6, y + 6, face.width() - 12, 4 * QFontMetricsF(detailsFont).lineSpacing());
        for (qreal scale = 1.0; scale >= 0.79; scale -= 0.1) {
            detailsFont.setPixelSize(qRound(10 * scale));
            const QRectF needed = QFontMetricsF(detailsFont).boundingRect(
                detailsRect.adjusted(0, 0, 0, 1000), Qt::AlignHCenter | Qt::TextWordWrap, look.card->description());
            if (needed.height() <= detailsRect.height()) {
                break;
            }
        }
        p.setFont(detailsFont);
        p.drawText(detailsRect, Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, look.card->description());
    }

    // Footer: when it pays and the price.
    const QFont priceFont = font(full ? 12 : 11, QFont::Bold);
    const qreal footerHeight = QFontMetricsF(priceFont).height();
    const QRectF footer(face.left() + 7, face.bottom() - (full ? 6 : 4) - footerHeight, face.width() - 14, footerHeight);
    const qreal coin = footerHeight * 0.8;
    drawCoin(p, QRectF(footer.right() - coin, footer.center().y() - coin / 2, coin, coin));
    p.setPen(kWhite);
    p.setFont(priceFont);
    p.drawText(footer.adjusted(0, 0, -coin - 3, 0), Qt::AlignRight | Qt::AlignVCenter, QString::number(look.card->price()));
    if (full) {
        QFont whenFont = font(9, QFont::Medium);
        p.setFont(whenFont);
        p.setOpacity(0.85);
        p.drawText(footer, Qt::AlignLeft | Qt::AlignVCenter, whenText(id));
        p.setOpacity(1);
    }
    p.restore();

    // Edge.
    p.setPen(QPen(QColor(0, 0, 0, 46), 2));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(face.adjusted(1, 1, -1, -1), radius - 1, radius - 1);

    // Activated by the last roll: a yellow glow.
    if (look.activated) {
        for (int i = 4; i >= 1; --i) {
            p.setPen(QPen(QColor(255, 214, 10, 40), 4 + i * 2.5));
            p.drawRoundedRect(face.adjusted(2, 2, -2, -2), radius - 2, radius - 2);
        }
        p.setPen(QPen(QColor(255, 214, 10), 4));
        p.drawRoundedRect(face.adjusted(2, 2, -2, -2), radius - 2, radius - 2);
    }

    // The badge or the count of copies.
    if (!look.badge.isEmpty() || look.count > 1) {
        const bool isBadge = !look.badge.isEmpty();
        const QString text = isBadge ? look.badge : QStringLiteral("\u00d7%1").arg(look.count);
        const QFont badgeFont = font(isBadge ? 10 : 12, isBadge ? QFont::Bold : QFont::Black);
        const QFontMetricsF metrics(badgeFont);
        const qreal w = metrics.horizontalAdvance(text) + (isBadge ? 10 : 12);
        const qreal h = metrics.height() + 4;
        const QPointF offset = isBadge ? QPointF(4, -6) : QPointF(6, -8);
        const QRectF capsule(face.right() - w + offset.x(), face.top() + offset.y(), w, h);
        p.setPen(isBadge ? Qt::NoPen : QPen(kWhite, 1.5));
        p.setBrush(isBadge ? QColor(245, 245, 245, 230) : color);
        p.drawRoundedRect(capsule, h / 2, h / 2);
        p.setPen(isBadge ? QColor(30, 30, 30) : kWhite);
        p.setFont(badgeFont);
        p.drawText(capsule, Qt::AlignCenter, text);
    }
    p.end();

    if (look.faded) {
        fade(image);
    }

    cache.insert(key, new QImage(image));
    return image;
}

} // namespace cardface

// ------------------------------------------------------------ the widget ---

CardFaceWidget::CardFaceWidget(std::shared_ptr<Card> card, cardface::Style style, QWidget *parent)
    : QWidget(parent)
    , m_hoverAnimation(new QVariantAnimation(this))
    , m_bounceAnimation(new QVariantAnimation(this))
{
    m_look.card = std::move(card);
    m_look.style = style;
    setFixedSize(scaledSize());
    setAttribute(Qt::WA_Hover);
    updateToolTip();

    m_hoverAnimation->setDuration(200);
    m_hoverAnimation->setEasingCurve(QEasingCurve::OutBack);
    connect(m_hoverAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_hoverScale = value.toReal();
        update();
    });

    // A spring up to 1.16, then a bouncy settle, as LandingBounce.
    m_bounceAnimation->setDuration(470);
    m_bounceAnimation->setStartValue(1.0);
    m_bounceAnimation->setKeyValueAt(0.255, 1.16);
    m_bounceAnimation->setKeyValueAt(0.55, 0.96);
    m_bounceAnimation->setKeyValueAt(0.78, 1.015);
    m_bounceAnimation->setEndValue(1.0);
    connect(m_bounceAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_bounceScale = value.toReal();
        update();
    });
}

CardId CardFaceWidget::cardId() const
{
    return m_look.card->id();
}

QRect CardFaceWidget::cardRect() const
{
    const qreal m = cardface::margin(m_look.style);
    const QSizeF card = cardface::cardSize(m_look.style);
    const qreal s = m_look.scale;
    return QRectF(m * s, m * s, card.width() * s, card.height() * s).toRect();
}

QSize CardFaceWidget::scaledSize() const
{
    const int m = cardface::margin(m_look.style);
    const QSize natural = cardface::cardSize(m_look.style) + QSize(2 * m, 2 * m);
    return QSize(qRound(natural.width() * m_look.scale), qRound(natural.height() * m_look.scale));
}

QSize CardFaceWidget::sizeHint() const
{
    return scaledSize();
}

void CardFaceWidget::setScale(qreal scale)
{
    if (qFuzzyCompare(m_look.scale, scale)) {
        return;
    }
    m_look.scale = scale;
    setFixedSize(scaledSize());
    update();
}

void CardFaceWidget::setCount(int count)
{
    if (m_look.count != count) {
        m_look.count = count;
        update();
    }
}

void CardFaceWidget::setBadge(const QString& badge)
{
    if (m_look.badge != badge) {
        m_look.badge = badge;
        update();
    }
}

void CardFaceWidget::setFaded(bool faded)
{
    if (m_look.faded != faded) {
        m_look.faded = faded;
        update();
    }
}

void CardFaceWidget::setActivated(bool activated)
{
    if (m_look.activated != activated) {
        m_look.activated = activated;
        update();
    }
}

void CardFaceWidget::setGhost(bool ghost)
{
    if (m_ghost != ghost) {
        m_ghost = ghost;
        update();
    }
}

void CardFaceWidget::setBuildable(bool buildable)
{
    if (m_buildable == buildable) {
        return;
    }
    m_buildable = buildable;
    setCursor(buildable ? Qt::PointingHandCursor : Qt::ArrowCursor);
    if (!buildable) {
        if (m_popover) {
            m_popover->close();
        }
        animateHover(false);
    } else if (m_hovering) {
        animateHover(true);
    }
    update();
}

void CardFaceWidget::setSelected(bool selected)
{
    if (m_selected != selected) {
        m_selected = selected;
        update();
    }
}

void CardFaceWidget::bounce()
{
    m_bounceAnimation->stop();
    m_bounceAnimation->start();
}

void CardFaceWidget::updateToolTip()
{
    setToolTip(QStringLiteral("%1: %2").arg(m_look.card->title(), m_look.card->description()));
    setAccessibleName(m_look.card->title());
    setAccessibleDescription(m_look.card->description());
}

void CardFaceWidget::paintEvent(QPaintEvent *)
{
    if (m_ghost) {
        return;
    }

    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);

    const qreal scale = m_hoverScale * m_bounceScale;
    const QPointF center = QRectF(rect()).center();
    p.translate(center);
    p.scale(scale, scale);
    p.translate(-center);

    p.drawImage(QPointF(0, 0), cardface::render(m_look, devicePixelRatioF()));

    // The outlines at the natural size, scaled with the card.
    p.scale(m_look.scale, m_look.scale);
    const qreal m = cardface::margin(m_look.style);
    const QRectF card(QPointF(m, m), QSizeF(cardface::cardSize(m_look.style)));
    const bool full = m_look.style == cardface::Style::Full;
    const QColor accent = palette().color(QPalette::Highlight);
    if (m_buildable) {
        QPen pen(accent, m_hovering ? 3 : 2);
        pen.setDashPattern({ 6.0 / pen.widthF(), 4.0 / pen.widthF() });
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        const qreal r = full ? 13 : 11;
        p.drawRoundedRect(card.adjusted(-4, -4, 4, 4), r, r);
    }
    if (m_selected) {
        p.setPen(QPen(accent, 4));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(card.adjusted(2, 2, -2, -2), 8, 8);
    }
}

void CardFaceWidget::enterEvent(QEnterEvent *event)
{
    m_hovering = true;
    if (m_buildable) {
        animateHover(true);
    }
    QWidget::enterEvent(event);
}

void CardFaceWidget::leaveEvent(QEvent *event)
{
    m_hovering = false;
    animateHover(false);
    QWidget::leaveEvent(event);
}

void CardFaceWidget::animateHover(bool hovering)
{
    const qreal target = hovering ? 1.04 : 1.0;
    if (qFuzzyCompare(m_hoverScale, target)) {
        update();
        return;
    }
    m_hoverAnimation->stop();
    m_hoverAnimation->setStartValue(m_hoverScale);
    m_hoverAnimation->setEndValue(target);
    m_hoverAnimation->start();
}

void CardFaceWidget::mousePressEvent(QMouseEvent *event)
{
    m_pressed = event->button() == Qt::LeftButton && cardRect().contains(event->position().toPoint());
    QWidget::mousePressEvent(event);
}

void CardFaceWidget::mouseReleaseEvent(QMouseEvent *event)
{
    const bool click = m_pressed && event->button() == Qt::LeftButton && rect().contains(event->position().toPoint());
    m_pressed = false;
    if (click) {
        emit clicked(cardId());
        if (m_buildable) {
            showBuildPopover();
        }
    }
    QWidget::mouseReleaseEvent(event);
}

/// The card's name and text, and a button to build it for its price.
void CardFaceWidget::showBuildPopover()
{
    if (m_popover) {
        m_popover->close();
    }

    auto *popover = new QDialog(this, Qt::Popup);
    popover->setAttribute(Qt::WA_DeleteOnClose);
    popover->setFixedWidth(260);
    m_popover = popover;

    auto *layout = new QVBoxLayout(popover);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(10);

    auto *name = new QLabel(m_look.card->title(), popover);
    QFont nameFont = name->font();
    nameFont.setBold(true);
    nameFont.setPixelSize(15);
    name->setFont(nameFont);
    layout->addWidget(name);

    auto *details = new QLabel(m_look.card->description(), popover);
    details->setWordWrap(true);
    details->setForegroundRole(QPalette::PlaceholderText);
    layout->addWidget(details);

    auto *buttons = new QHBoxLayout();
    auto *cancel = new QPushButton(tr("Cancel"), popover);
    auto *build = new QPushButton(tr("Build for %1").arg(GameSession::coinsText(m_look.card->price())), popover);
    build->setDefault(true);
    build->setAutoDefault(true);
    cancel->setAutoDefault(false);
    buttons->addWidget(cancel);
    buttons->addStretch();
    buttons->addWidget(build);
    layout->addLayout(buttons);

    const CardId id = cardId();
    connect(cancel, &QPushButton::clicked, popover, &QDialog::reject);
    connect(build, &QPushButton::clicked, popover, [this, popover, id]() {
        popover->accept();
        emit buildRequested(id);
    });

    popover->adjustSize();
    const QRect card = cardRect();
    QPoint position = mapToGlobal(QPoint(card.center().x() - popover->width() / 2, card.bottom() + 8));
    if (QScreen *screen = this->screen()) {
        const QRect available = screen->availableGeometry();
        if (position.y() + popover->height() > available.bottom()) {
            position.setY(mapToGlobal(card.topLeft()).y() - popover->height() - 8);
        }
        position.setX(qBound(available.left(), position.x(), available.right() - popover->width()));
    }
    popover->move(position);
    popover->show();
    build->setFocus();
}
