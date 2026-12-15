#include "diceroller.h"

#include <QRandomGenerator>

DiceRoller::DiceRoller()
{
}

int DiceRoller::rollDice(int diceNumber)
{
    int total = 0;
    for (int i = 0; i < diceNumber; ++i) {
        total += rollOneDie();
    }
    return total;
}

void DiceRoller::setDieSource(DieSource source)
{
    m_dieSource = std::move(source);
}

int DiceRoller::rollOneDie()
{
    if (m_dieSource) {
        return m_dieSource();
    }
    return QRandomGenerator::global()->bounded(1, m_diceSidesNumber + 1);
}
