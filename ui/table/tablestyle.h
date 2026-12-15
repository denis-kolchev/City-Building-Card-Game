#ifndef TABLESTYLE_H
#define TABLESTYLE_H

// Fonts and colors of the table, in device independent pixels, so the table
// looks the same on macOS, Windows and Linux, light or dark.

#include <QFont>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPixmap>

namespace tablestyle {

/// The background of the market and the turn panel: a little off the window's.
inline QColor secondaryBackground(const QPalette& palette)
{
    const QColor window = palette.color(QPalette::Window);
    return window.lightness() > 128 ? window.darker(104) : window.lighter(125);
}

/// A length of the table at the table's scale: 1 at the natural size, less
/// when the table is fitted into the window.
inline int scaled(qreal length, qreal scale)
{
    return qRound(length * scale);
}

/// A font size at the table's scale; small, but still drawn.
inline int scaledFont(qreal pixelSize, qreal scale)
{
    return qMax(6, qRound(pixelSize * scale));
}

inline void setTitleFont(QLabel *label, int pixelSize, int weight = QFont::Bold)
{
    QFont f = label->font();
    f.setPixelSize(pixelSize);
    f.setWeight(QFont::Weight(weight));
    label->setFont(f);
}

inline void setCaptionFont(QLabel *label, qreal scale = 1.0)
{
    QFont f = label->font();
    f.setPixelSize(scaledFont(11, scale));
    label->setFont(f);
}

/// A person or a bot, filled when it is their turn.
inline QPixmap playerIcon(bool bot, bool active, const QPalette& palette, int size, qreal dpr)
{
    QPixmap pixmap(qRound(size * dpr), qRound(size * dpr));
    pixmap.setDevicePixelRatio(dpr);
    pixmap.fill(Qt::transparent);

    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    QColor color = active ? palette.color(QPalette::Highlight) : palette.color(QPalette::PlaceholderText);
    const QRectF box(1.5, 1.5, size - 3, size - 3);
    p.setPen(QPen(color, 1.8));
    p.setBrush(active ? color : Qt::transparent);
    const QColor mark = active ? palette.color(QPalette::HighlightedText) : color;

    if (bot) {
        // A chip: a rounded square with pins.
        const QRectF chip = box.adjusted(4, 4, -4, -4);
        p.drawRoundedRect(chip, 3, 3);
        p.setPen(QPen(color, 1.6));
        for (int i = 0; i < 3; ++i) {
            const qreal at = chip.left() + chip.width() * (i + 1) / 4;
            p.drawLine(QPointF(at, box.top()), QPointF(at, chip.top()));
            p.drawLine(QPointF(at, chip.bottom()), QPointF(at, box.bottom()));
            const qreal y = chip.top() + chip.height() * (i + 1) / 4;
            p.drawLine(QPointF(box.left(), y), QPointF(chip.left(), y));
            p.drawLine(QPointF(chip.right(), y), QPointF(box.right(), y));
        }
        p.setPen(Qt::NoPen);
        p.setBrush(mark);
        p.drawRoundedRect(chip.adjusted(4, 4, -4, -4), 1.5, 1.5);
    } else {
        // A person in a circle.
        p.drawEllipse(box);
        p.setPen(Qt::NoPen);
        p.setBrush(mark);
        const qreal s = box.width();
        p.drawEllipse(QPointF(box.center().x(), box.top() + s * 0.38), s * 0.16, s * 0.16);
        QPainterPath body;
        body.addEllipse(QPointF(box.center().x(), box.top() + s * 0.86), s * 0.3, s * 0.22);
        QPainterPath circle;
        circle.addEllipse(box.adjusted(1, 1, -1, -1));
        p.drawPath(body.intersected(circle));
    }
    return pixmap;
}

} // namespace tablestyle

#endif // TABLESTYLE_H
