#include "cardflight.h"

#include <QEasingCurve>
#include <QPainter>
#include <QVariantAnimation>

#include <algorithm>
#include <cmath>

namespace {

constexpr qreal kPi = 3.14159265358979323846; // M_PI is not standard; MSVC hides it

qreal lerp(qreal a, qreal b, qreal t)
{
    return a + (b - a) * t;
}

qreal smoothstep(qreal edge0, qreal edge1, qreal x)
{
    const qreal t = std::clamp((x - edge0) / (edge1 - edge0), 0.0, 1.0);
    return t * t * (3 - 2 * t);
}

/// SwiftUI's .timingCurve(0.45, 0, 0.25, 1).
QEasingCurve flightCurve()
{
    QEasingCurve curve(QEasingCurve::BezierSpline);
    curve.addCubicBezierSegment(QPointF(0.45, 0), QPointF(0.25, 1), QPointF(1, 1));
    return curve;
}

} // namespace

CardFlightLayer::CardFlightLayer(QWidget *parent)
    : QWidget(parent)
    , m_animation(new QVariantAnimation(this))
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setFocusPolicy(Qt::NoFocus);

    m_animation->setDuration(kDuration);
    m_animation->setStartValue(0.0);
    m_animation->setEndValue(1.0);
    m_animation->setEasingCurve(flightCurve());
    connect(m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_progress = value.toReal();
        update();
    });
    connect(m_animation, &QVariantAnimation::finished, this, [this]() {
        const int id = m_flightId;
        m_card.reset();
        m_flightId = -1;
        hide();
        emit landed(id);
    });
    hide();
}

bool CardFlightLayer::isFlying() const
{
    return m_animation->state() == QAbstractAnimation::Running;
}

void CardFlightLayer::fly(int flightId, std::shared_ptr<Card> card, const QRectF& from, const QRectF& to)
{
    if (isFlying()) {
        // A new purchase before the old card landed: the old one lands now.
        m_animation->stop();
        emit landed(m_flightId);
    }
    m_flightId = flightId;
    m_card = std::move(card);
    m_from = from;
    m_to = to;
    m_progress = 0;
    setGeometry(parentWidget()->rect());
    raise();
    show();
    m_animation->start();
}

/// A quadratic curve that rises above both ends.
QPointF CardFlightLayer::point(qreal t) const
{
    const QPointF start = m_from.center();
    const QPointF end = m_to.center();
    const QPointF control((start.x() + end.x()) / 2, std::min(start.y(), end.y()) - 90);
    const qreal u = 1 - t;
    return u * u * start + 2 * u * t * control + t * t * end;
}

void CardFlightLayer::paintEvent(QPaintEvent *)
{
    if (!m_card) {
        return;
    }

    const qreal t = m_progress;
    const qreal lift = std::sin(kPi * t);
    const QSizeF size(lerp(m_from.width(), m_to.width(), t), lerp(m_from.height(), m_to.height(), t));
    // The full face gives way to the compact one in the middle of the flight.
    const qreal compact = smoothstep(0.25, 0.75, t);

    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    p.translate(point(t));
    p.rotate(-7 * lift);
    p.scale(1 + 0.15 * lift, 1 + 0.15 * lift);

    const QRectF body(-size.width() / 2, -size.height() / 2, size.width(), size.height());

    // A soft shadow that grows as the card rises.
    if (lift > 0.01) {
        p.save();
        p.setPen(Qt::NoPen);
        const qreal radius = 14 * lift;
        const QRectF shadow = body.translated(0, 10 * lift);
        for (int i = 6; i >= 1; --i) {
            const qreal grow = radius * i / 6;
            p.setBrush(QColor(0, 0, 0, int(0.35 * 255 * lift / 6)));
            p.drawRoundedRect(shadow.adjusted(-grow, -grow, grow, grow), 10 + grow, 10 + grow);
        }
        p.restore();
    }

    const qreal dpr = devicePixelRatioF();
    auto drawFace = [&](cardface::Style style, qreal opacity) {
        if (opacity <= 0.001) {
            return;
        }
        const QSizeF natural = cardface::cardSize(style);
        const qreal fit = std::min(size.width() / natural.width(), size.height() / natural.height());
        const qreal m = cardface::margin(style);
        const QSizeF drawn((natural.width() + 2 * m) * fit, (natural.height() + 2 * m) * fit);
        cardface::Look look;
        look.card = m_card;
        look.style = style;
        p.setOpacity(opacity);
        p.drawImage(QRectF(-drawn.width() / 2, -drawn.height() / 2, drawn.width(), drawn.height()),
                    cardface::render(look, dpr));
    };
    drawFace(cardface::Style::Full, 1 - compact);
    drawFace(cardface::Style::Compact, compact);
}
