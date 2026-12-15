#include "shoppingmall.h"

ShoppingMall::ShoppingMall(const QString& title,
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


void ShoppingMall::activate(QVector<std::shared_ptr<Player>>& players,
                            Player& owner,
                            Player& activePlayer,
                            int dice1,
                            int dice2)
{
    // No effect of its own: Cafe, Restaurant, Bakery and Shop add a coin
    // when their owner has the Shopping Mall.
}
