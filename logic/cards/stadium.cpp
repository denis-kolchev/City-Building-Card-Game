#include "stadium.h"

#include <algorithm>

Stadium::Stadium(const QString& title,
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

void Stadium::activate(QVector<std::shared_ptr<Player>>& players,
                       Player& owner,
                       Player& activePlayer,
                       int dice1,
                       int dice2)
{
    // Every opponent pays the owner 2 coins, or what they have (README).
    const int MONEY_TO_TAKE = 2;
    if (!hasActivationValue(dice1 + dice2) || &owner != &activePlayer) {
        return;
    }

    for (const auto& player : players) {
        if (player.get() == &activePlayer) {
            continue;
        }

        const int coins = std::min(player->balance(), MONEY_TO_TAKE);
        player->deductMoney(coins);
        activePlayer.addCoins(coins);
        qDebug() << "--- " << m_title << " - " << player->name() << " pays " << coins << " to " << activePlayer.name();
    }
}
