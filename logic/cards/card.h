#ifndef CARD_H
#define CARD_H

// What the Qt interface shows for a card. The rules live in core/
// (cbcg::Game); this class only carries the texts, the picture and the
// numbers printed on the card.

#include <cbcg/cards.h>

#include <QSet>
#include <QString>

#include <memory>

using CardId = cbcg::CardId;

enum class CardType {
    Agricultural,
    Business,
    Dining,
    Farm,
    Fruit,
    Landmark, // landmarks and purple cards, as the card widgets draw them
    Mining,
    Production,
    Ship,
    Shop,
};

class Card {
public:
    Card(const QString& title,
         const QString& description,
         const QString& imagePath,
         const QSet<int> &activationValues,
         CardType type,
         int pack,
         int price,
         CardId id);

    /// Activation values are {0} for landmarks.
    QSet<int> activationValues() const;

    QString description() const;

    CardId id() const;

    QString imagePath() const;

    bool hasActivationValue(int diceRoll) const;

    int pack() const;

    int price() const;

    QString title() const;

    CardType type() const;

protected:
    QString m_title;
    QString m_description;
    QString m_imagePath;
    QSet<int> m_activationValues;
    CardType m_type;
    int m_pack;
    int m_price;
    CardId m_id;
};

/// The card widgets' type for a card of the rules.
CardType displayCardType(CardId id);

/// Activation values as the widgets expect them: the dice range, or {0}.
QSet<int> displayActivationValues(CardId id);

#endif // CARD_H
