#ifndef CARDFACE_H
#define CARDFACE_H

// A card face drawn from the card's data, as CardView.swift of the Mac app:
// color, the dice that activate it, the picture, name, description and price.

#include "../../logic/cards/card.h"

#include <QImage>
#include <QPointer>
#include <QSize>
#include <QWidget>

#include <memory>

class QVariantAnimation;
class QDialog;

namespace cardface {

enum class Style { Full, Compact };

/// The card itself: 128x250 in the market, 96x150 on a table.
QSize cardSize(Style style);

/// Room around the card in a CardFaceWidget for the count badge, the build
/// outline and the hover and landing scale.
int margin(Style style);

QColor tint(CardId id);

/// "When it pays" line of a full card.
QString whenText(CardId id);

/// "5" or "9-10" (en dash); a star for landmarks.
QString rollText(CardId id);

struct Look {
    std::shared_ptr<Card> card;
    Style style = Style::Full;
    /// Copies owned; shown as "x2" when more than one.
    int count = 1;
    /// A small label in the corner instead of the count.
    QString badge;
    /// An unbuilt landmark or a sold out card.
    bool faded = false;
    /// The last roll activated this card.
    bool activated = false;
    /// Drawn smaller when the table is fitted into the window.
    qreal scale = 1.0;
};

/// The card with its margin, at the look's scale and the screen's pixel
/// ratio; cached.
QImage render(const Look& look, qreal devicePixelRatio);

/// A coin: the currency mark, drawn so it looks the same on every system.
void drawCoin(class QPainter& painter, const QRectF& rect);

} // namespace cardface

/// One card on the table or in the market. A buildable card shows a dashed
/// outline, grows a little under the mouse and asks to confirm a click, so a
/// stray click does not spend coins.
class CardFaceWidget : public QWidget
{
    Q_OBJECT

public:
    explicit CardFaceWidget(std::shared_ptr<Card> card, cardface::Style style, QWidget *parent = nullptr);

    CardId cardId() const;
    cardface::Style style() const { return m_look.style; }
    /// The card's rectangle inside the widget, without the margin.
    QRect cardRect() const;

    /// Draws the card and its margin smaller (or larger) than the natural
    /// size, for a table fitted into the window.
    void setScale(qreal scale);
    qreal scale() const { return m_look.scale; }

    void setCount(int count);
    void setBadge(const QString& badge);
    void setFaded(bool faded);
    void setActivated(bool activated);
    /// Keeps the place, draws nothing: the card is still flying here.
    void setGhost(bool ghost);
    /// The active player may build it: the click asks to confirm.
    void setBuildable(bool buildable);
    /// A selected card in a dialog.
    void setSelected(bool selected);

    /// A short bounce when a bought card lands.
    void bounce();

    QSize sizeHint() const override;

signals:
    /// Confirmed in the build popover.
    void buildRequested(CardId id);
    /// Any left click, for card pickers.
    void clicked(CardId id);

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    /// The card with its margin, at the widget's scale.
    QSize scaledSize() const;
    void animateHover(bool hovering);
    void showBuildPopover();
    void updateToolTip();

    cardface::Look m_look;
    bool m_ghost = false;
    bool m_buildable = false;
    bool m_selected = false;
    bool m_hovering = false;
    bool m_pressed = false;
    qreal m_hoverScale = 1.0;
    qreal m_bounceScale = 1.0;
    QVariantAnimation *m_hoverAnimation = nullptr;
    QVariantAnimation *m_bounceAnimation = nullptr;
    QPointer<QDialog> m_popover;
};

#endif // CARDFACE_H
