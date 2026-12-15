#include "testgame.h"

#include <catch2/catch_test_macros.hpp>

namespace {

QString cardName(const std::shared_ptr<Card>& card)
{
    REQUIRE(card != nullptr);
    return card->title();
}

QString numbers(const QVector<int>& values)
{
    QStringList parts;
    for (int value : values) {
        parts << QString::number(value);
    }
    return parts.join(',');
}

} // namespace

TestGame::TestGame(int playerCount)
    : TestGame(cbcg::Game::initialState(playerCount))
{
}

TestGame::TestGame(cbcg::GameState state)
{
    REQUIRE(m_reader.isConfigDataReady());
    m_logic.setCardCatalog(m_reader.readCatalog());

    QObject::connect(&m_logic, &GameLogic::gameWon, [this](int p) { record(QString("gameWon %1").arg(p)); });
    QObject::connect(&m_logic, &GameLogic::requestDiceRerollConfirmation, [this](int p, QVector<int> d) {
        record(QString("requestDiceRerollConfirmation %1 %2").arg(p).arg(numbers(d)));
    });
    QObject::connect(&m_logic, &GameLogic::requestBusinessSwap, [this](int p, QStringList options) {
        record(QString("requestBusinessSwap %1 %2 options").arg(p).arg(options.size()));
    });
    QObject::connect(&m_logic, &GameLogic::sendBankGetsCard, [this](std::shared_ptr<Card> c) {
        record("sendBankGetsCard " + cardName(c));
    });
    QObject::connect(&m_logic, &GameLogic::sendBankLoosesCard, [this](std::shared_ptr<Card> c) {
        record("sendBankLoosesCard " + cardName(c));
    });
    QObject::connect(&m_logic, &GameLogic::sendCardPurchaseFailed, [this](int p, CardId id, QString message) {
        record(QString("sendCardPurchaseFailed %1 %2 %3").arg(p).arg(cbcg::index(id)).arg(message));
    });
    QObject::connect(&m_logic, &GameLogic::sendDiceRollResult, [this](int p, QVector<int> d) {
        record(QString("sendDiceRollResult %1 %2").arg(p).arg(numbers(d)));
    });
    QObject::connect(&m_logic, &GameLogic::sendPlayerBalanceChanged, [this](int p, int coins) {
        record(QString("sendPlayerBalanceChanged %1 %2").arg(p).arg(coins));
    });
    QObject::connect(&m_logic, &GameLogic::sendPlayerGetsCard, [this](int p, std::shared_ptr<Card> c) {
        record(QString("sendPlayerGetsCard %1 ").arg(p) + cardName(c));
    });
    QObject::connect(&m_logic, &GameLogic::sendPlayerLoosesCard, [this](int p, std::shared_ptr<Card> c) {
        record(QString("sendPlayerLoosesCard %1 ").arg(p) + cardName(c));
    });
    QObject::connect(&m_logic, &GameLogic::sendRollTwoDiceAvailable, [this](int p) {
        record(QString("sendRollTwoDiceAvailable %1").arg(p));
    });
    QObject::connect(&m_logic, &GameLogic::finishIncomeState, [this](int p) { record(QString("finishIncomeState %1").arg(p)); });
    QObject::connect(&m_logic, &GameLogic::finishPurchaseState, [this](int p) { record(QString("finishPurchaseState %1").arg(p)); });
    QObject::connect(&m_logic, &GameLogic::finishWaitState, [this](int p) { record(QString("finishWaitState %1").arg(p)); });

    auto dice = m_dice;
    m_logic.startGame(std::move(state), [dice]() {
        REQUIRE_FALSE(dice->empty());
        const int value = dice->front();
        dice->pop_front();
        return value;
    });
}

GameLogic& TestGame::logic()
{
    return m_logic;
}

const cbcg::GameState& TestGame::state()
{
    REQUIRE(m_logic.state() != nullptr);
    return *m_logic.state();
}

void TestGame::queueDice(std::initializer_list<int> dice)
{
    m_dice->insert(m_dice->end(), dice.begin(), dice.end());
}

void TestGame::roll(std::initializer_list<int> dice)
{
    REQUIRE(m_dice->empty());
    queueDice(dice);
    m_logic.handleRollDiceButtonClicked(int(dice.size()));
    REQUIRE(m_dice->empty());
}

QStringList TestGame::takeLog()
{
    QStringList log;
    log.swap(m_log);
    return log;
}

void TestGame::record(const QString& entry)
{
    m_log << entry;
}
