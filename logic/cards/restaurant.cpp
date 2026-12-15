#include "restaurant.h"

#include <algorithm>

Restaurant::Restaurant(const QString& title,
                       const QString& description,
                       const QString& imagePath,
                       const QSet<int>& activationValues,
                       CardType type,
                       int pack,
                       int price,
                       CardId id)
    : Card(title,
           description,
           imagePath,
           activationValues,
           type,
           pack,
           price,
           id)
{
}

void Restaurant::activate(QVector<std::shared_ptr<Player>>& players,
                          Player& owner,
                          Player& activePlayer,
                          int dice1,
                          int dice2)
{
    if (&activePlayer == &owner || !hasActivationValue(dice1 + dice2)) {
        return; // the active player doesn't get income from their own restaurant
    }

    const int coinsToTake = 2 + (owner.hasCard(CardId::ShoppingMall) ? 1 : 0);
    const int coins = std::min(activePlayer.balance(), coinsToTake);
    activePlayer.deductMoney(coins);
    owner.addCoins(coins);
}
