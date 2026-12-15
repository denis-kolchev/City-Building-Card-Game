#include "player.h"

#include <QDebug>

Player::Player(QString name, int id, QObject *parent)
    : m_name(name)
    , m_id(id)
    , m_coins(START_COINS_NUMBER)
    , m_cardInventory(new CardInventory())
    , QObject(parent)
{
}

Player::~Player()
{
    qDebug() << "Player is destroyed";
}

void Player::activateCards(CardColor color,
                           QVector<std::shared_ptr<Player>>& players,
                           Player& activePlayer,
                           int dice1,
                           int dice2)
{
    const QMap<std::shared_ptr<Card>, int>* cards = nullptr;
    switch (color) {
    case CardColor::Red:
        cards = &m_cardInventory->redCards();
        break;
    case CardColor::Green:
        cards = &m_cardInventory->greenCards();
        break;
    case CardColor::Blue:
        cards = &m_cardInventory->blueCards();
        break;
    case CardColor::Purple:
        cards = &m_cardInventory->purpleCards();
        break;
    }

    // Copy: an effect may change the inventory while we iterate.
    const auto stacks = *cards;
    for (auto it = stacks.begin(), ite = stacks.end(); it != ite; ++it) {
        for (int i = 0; i < it.value(); ++i) {
            it.key()->activate(players, *this, activePlayer, dice1, dice2);
        }
    }
}

void Player::addCard(std::shared_ptr<Card> card)
{
    m_cardInventory->addCard(card);
    emit playerGetsCard(m_id, card);
}

void Player::addCoins(int amount)
{
    m_coins += amount;
    emit playerBalanceChanged(m_id, m_coins);
}

int Player::balance() const {
    return m_coins;
}

bool Player::canRerollDice()
{
    return m_canRerollDice;
}

bool Player::canRollTwoDice()
{
    return m_canRollTwoDice;
}

void Player::deductMoney(int amount)
{
    m_coins -= amount;
    emit playerBalanceChanged(m_id, m_coins);
}

int Player::id()
{
    return m_id;
}

std::shared_ptr<Card> Player::findCardById(CardId cardId)
{
    return m_cardInventory->findCardById(cardId);
}

QMap<std::shared_ptr<Card>, int> Player::getCards()
{
    return m_cardInventory->getCards();
}

const QMap<std::shared_ptr<Card>, int>& Player::getBlueCards() const
{
    return m_cardInventory->blueCards();
}

const QMap<std::shared_ptr<Card>, int>& Player::getGreenCards() const
{
    return m_cardInventory->greenCards();
}

const QMap<std::shared_ptr<Card>, int>& Player::getPurpleCards() const
{
    return m_cardInventory->purpleCards();
}

const QMap<std::shared_ptr<Card>, int>& Player::getRedCards() const
{
    return m_cardInventory->redCards();
}

const QMap<std::shared_ptr<Card>, int>& Player::getLandmarks()
{
    return m_cardInventory->landmarks();
}

bool Player::hasCard(CardId cardId)
{
    return m_cardInventory->findCardById(cardId) != nullptr;
}

int Player::howManyCardsOfType(std::shared_ptr<Card> card)
{
    if (!card) {
        return 0;
    }

    int count = 0;
    const auto& cards = m_cardInventory->getCards();
    for (auto it = cards.begin(), ite = cards.end(); it != ite; ++it) {
        if (it.key()->id() == card->id()) {
            count += it.value();
        }
    }
    return count;
}

QString Player::name() const
{
    return m_name;
}

void Player::removeCard(std::shared_ptr<Card> card)
{
    m_cardInventory->removeCard(card);
    emit playerLoosesCard(m_id, card);
}

void Player::setCanRerollDice(bool canReroll)
{
    m_canRerollDice = canReroll;
}

void Player::setCanRollTwoDice(bool canRollTwoDice)
{
    m_canRollTwoDice = canRollTwoDice;
}
