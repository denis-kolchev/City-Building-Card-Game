#ifndef DICEROLLER_H
#define DICEROLLER_H

#include <functional>

class DiceRoller
{
public:
    /// Returns the value of one die, 1..6. Tests replace it to get known rolls.
    using DieSource = std::function<int()>;

    DiceRoller();

    int rollDice(int diceNumber = 6);

    void setDieSource(DieSource source);

private:
    int rollOneDie();

    const int m_diceSidesNumber = 6;
    DieSource m_dieSource;
};

#endif // DICEROLLER_H
