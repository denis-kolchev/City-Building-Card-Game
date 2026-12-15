#include "tvcenter.h"

#include <algorithm>

TVCenter::TVCenter(const QString& title,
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

void TVCenter::activate(QVector<std::shared_ptr<Player>>& players,
                        Player& owner,
                        Player& activePlayer,
                        int dice1,
                        int dice2)
{
    // Takes 5 coins, or what they have, from the richest opponent.
    // On a tie the opponent who comes first after the owner pays.
    const int MONEY_TO_TAKE = 5;
    if (!hasActivationValue(dice1 + dice2) || &owner != &activePlayer) {
        return;
    }

    int ownerIndex = -1;
    for (int i = 0; i < players.size(); ++i) {
        if (players[i].get() == &activePlayer) {
            ownerIndex = i;
        }
    }
    if (ownerIndex < 0) {
        return;
    }

    std::shared_ptr<Player> richestPlayer;
    for (int step = 1; step < players.size(); ++step) {
        const auto& player = players[(ownerIndex + step) % players.size()];
        if (!richestPlayer || player->balance() > richestPlayer->balance()) {
            richestPlayer = player;
        }
    }
    if (!richestPlayer) {
        return;
    }

    const int coins = std::min(richestPlayer->balance(), MONEY_TO_TAKE);
    richestPlayer->deductMoney(coins);
    activePlayer.addCoins(coins);
    qDebug() << "--- " << m_title << " - " << richestPlayer->name() << " pays " << coins << " to " << activePlayer.name();
}
