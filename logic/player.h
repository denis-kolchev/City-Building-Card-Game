#ifndef PLAYER_H
#define PLAYER_H

#include <QString>
#include <QMap>
#include <QObject>

#include "cardinventory.h"
#include "icardcontainer.h"
#include "../logic/cards/card.h"

const int START_COINS_NUMBER = 3;

/// Card groups in the order the README activates them.
enum class CardColor {
    Red,    // restaurants: take coins from the active player
    Green,  // medium businesses: pay the active player only
    Blue,   // small businesses: pay every player
    Purple, // large businesses: active player only
};

class Player : public QObject, public ICardContainer
{
    Q_OBJECT

public:
    Player(QString name, int id, QObject *parent = nullptr);

    ~Player();

    /// Activates this player's cards of one color for the given roll.
    void activateCards(CardColor color,
                       QVector<std::shared_ptr<Player>>& players,
                       Player& activePlayer,
                       int dice1,
                       int dice2);

    void addCard(std::shared_ptr<Card> card) override;

    void addCoins(int amount);

    int balance() const;

    bool canRerollDice();

    bool canRollTwoDice();

    void deductMoney(int amount);

    int id();

    std::shared_ptr<Card> findCardById(CardId cardId);

    QMap<std::shared_ptr<Card>, int> getCards();

    const QMap<std::shared_ptr<Card>, int>& getBlueCards() const;

    const QMap<std::shared_ptr<Card>, int>& getGreenCards() const;

    const QMap<std::shared_ptr<Card>, int>& getPurpleCards() const;

    const QMap<std::shared_ptr<Card>, int>& getRedCards() const;

    const QMap<std::shared_ptr<Card>, int>& getLandmarks();

    bool hasCard(CardId cardId);

    /// How many cards with the same id as the given one the player owns.
    int howManyCardsOfType(std::shared_ptr<Card> card);

    QString name() const;

    void removeCard(std::shared_ptr<Card> card) override;

    void setCanRerollDice(bool canReroll);

    void setCanRollTwoDice(bool canRollTwoDice);

signals:
    void playerGetsCard(int playerId, std::shared_ptr<Card> card);

    void playerLoosesCard(int playerId, std::shared_ptr<Card> card);

    void playerBalanceChanged(int playerId, int balance);

private:
    QString m_name;
    std::shared_ptr<CardInventory> m_cardInventory;
    int m_coins;
    int m_id;

    bool m_canRerollDice = false;
    bool m_canRollTwoDice = false;
};


#endif // PLAYER_H
