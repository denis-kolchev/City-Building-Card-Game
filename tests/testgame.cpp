#include "testgame.h"

#include "logic/carddatahandler.h"

#include <catch2/catch_test_macros.hpp>

#include <QEventLoop>
#include <QTimer>

namespace {

class CapturingHandler : public CardDataHandler
{
public:
    void handleCardData(QVector<std::shared_ptr<Card>> data) override
    {
        cards = data;
    }

    QVector<std::shared_ptr<Card>> cards;
};

} // namespace

TestGame::TestGame(int playerCount)
{
    REQUIRE(m_reader.isConfigDataReady());

    QObject::connect(&m_logic, &GameLogic::requestCardData,
                     &m_reader, &CardDataConfigReader::handleRequestCardData);

    m_logic.setDieSource([this]() {
        REQUIRE_FALSE(m_dice.empty());
        const int value = m_dice.front();
        m_dice.pop_front();
        return value;
    });

    m_logic.handleConfigDataReadyToRead();
    m_logic.handleCreatePlayers(playerCount);
}

GameLogic& TestGame::logic()
{
    return m_logic;
}

std::shared_ptr<Player> TestGame::player(int playerId)
{
    auto player = m_logic.player(playerId);
    REQUIRE(player != nullptr);
    return player;
}

std::shared_ptr<Card> TestGame::newCard(CardId cardId)
{
    auto handler = std::make_shared<CapturingHandler>();
    m_reader.handleRequestCardData(cardId, cardId, handler);
    REQUIRE(handler->cards.size() == 1);
    REQUIRE(handler->cards.front() != nullptr);
    REQUIRE(handler->cards.front()->id() == cardId);
    return handler->cards.front();
}

void TestGame::give(int playerId, CardId cardId, int count)
{
    for (int i = 0; i < count; ++i) {
        player(playerId)->addCard(newCard(cardId));
    }
}

void TestGame::takeAway(int playerId, CardId cardId)
{
    auto card = player(playerId)->findCardById(cardId);
    REQUIRE(card != nullptr);
    player(playerId)->removeCard(card);
}

void TestGame::setCoins(int playerId, int coins)
{
    auto p = player(playerId);
    p->deductMoney(p->balance());
    p->addCoins(coins);
}

int TestGame::coins(int playerId)
{
    return player(playerId)->balance();
}

void TestGame::roll(std::initializer_list<int> dice)
{
    REQUIRE(m_dice.empty());
    m_dice.assign(dice.begin(), dice.end());
    m_logic.handleRollDiceButtonClicked(int(dice.size()));
    REQUIRE(m_dice.empty());
}

void TestGame::buy(CardId cardId)
{
    m_logic.handleCardClickedForPurchase(cardId);
}

void TestGame::skip()
{
    m_logic.handleSkipButtonClicked();
}

void pumpEvents(int milliseconds)
{
    QEventLoop loop;
    QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
    loop.exec();
}
