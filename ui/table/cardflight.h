#ifndef CARDFLIGHT_H
#define CARDFLIGHT_H

// Draws the bought card flying from the market to the buyer's table, as
// CardFlight.swift of the Mac app: it lifts off the market in an arc, turns a
// little and shrinks from the market's full face to the table's compact one.

#include "cardface.h"

#include <QRectF>
#include <QWidget>

class QVariantAnimation;

class CardFlightLayer : public QWidget
{
    Q_OBJECT

public:
    /// Covers `parent` and lets the mouse through.
    explicit CardFlightLayer(QWidget *parent);

    /// Flies the card between two card rectangles in this widget's coordinates.
    void fly(int flightId, std::shared_ptr<Card> card, const QRectF& from, const QRectF& to);

    bool isFlying() const;

    static constexpr int kDuration = 750;

signals:
    void landed(int flightId);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QPointF point(qreal t) const;

    QVariantAnimation *m_animation;
    std::shared_ptr<Card> m_card;
    QRectF m_from;
    QRectF m_to;
    qreal m_progress = 0;
    int m_flightId = -1;
};

#endif // CARDFLIGHT_H
