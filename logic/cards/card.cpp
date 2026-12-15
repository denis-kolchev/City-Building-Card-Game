#include "card.h"
#include <QtCore/qdebug.h>

Card::Card(const QString& title,
           const QString& description,
           const QString& imagePath,
           const QSet<int>& activationValues,
           CardType type,
           int pack,
           int price,
           CardId id)
    : m_title(title)
    , m_description(description)
    , m_imagePath(imagePath)
    , m_activationValues(activationValues)
    , m_type(type)
    , m_pack(pack)
    , m_price(price)
    , m_id(id)
{
}

QSet<int> Card::activationValues() const {
    return m_activationValues;
}

QString Card::description() const {
    return m_description;
}

CardId Card::id() const {
    return m_id;
}

QString Card::imagePath() const {
    return m_imagePath;
}

bool Card::hasActivationValue(int diceRoll) const {
    return m_activationValues.find(diceRoll) != m_activationValues.end();
}

int Card::pack() const {
    return m_pack;
}

int Card::price() const {
    return m_price;
}

QString Card::title() const {
    return m_title;
}

CardType Card::type() const {
    return m_type;
}

CardType displayCardType(CardId id)
{
    switch (cbcg::cardInfo(id).type) {
    case cbcg::CardType::Agricultural: return CardType::Agricultural;
    case cbcg::CardType::Farm:         return CardType::Farm;
    case cbcg::CardType::Shop:         return CardType::Shop;
    case cbcg::CardType::Dining:       return CardType::Dining;
    case cbcg::CardType::Mining:       return CardType::Mining;
    case cbcg::CardType::Production:   return CardType::Production;
    case cbcg::CardType::Fruit:        return CardType::Fruit;
    case cbcg::CardType::Major:        return CardType::Landmark;
    case cbcg::CardType::Landmark:     return CardType::Landmark;
    }
    return CardType::Landmark;
}

QSet<int> displayActivationValues(CardId id)
{
    const auto& info = cbcg::cardInfo(id);
    if (info.rollMin == 0) {
        return { 0 };
    }

    QSet<int> values;
    for (int roll = info.rollMin; roll <= info.rollMax; ++roll) {
        values.insert(roll);
    }
    return values;
}
