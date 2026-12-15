#include "gamelogic.h"
#include "../carddataconfigreader.h"
#include "bankcardshandler.h"
#include "initialplayercardshandler.h"

#include <QCoreApplication>
#include <QDir>
#include <QMetaMethod>

GameLogic::GameLogic(QObject *parent)
    : m_bank(std::make_shared<Bank>())
    , m_cardToWinIds{ CardId::RailwayStation,
                     CardId::ShoppingMall,
                     CardId::AmusementPark,
                     CardId::RadioTower }
    , m_currentPlayerId(0)
    , QObject(parent)
{
    // banks as part of game logic sends signals to UI
    connect(m_bank.get(), &Bank::bankGetsCard, this, &GameLogic::sendBankGetsCard);
    connect(m_bank.get(), &Bank::bankLoosesCard, this, &GameLogic::sendBankLoosesCard);
}

GameLogic::~GameLogic()
{
}

int GameLogic::currentPlayerId() const
{
    return m_currentPlayerId;
}

std::shared_ptr<Bank> GameLogic::bank() const
{
    return m_bank;
}

std::shared_ptr<Player> GameLogic::player(int playerId) const
{
    if (playerId < 0 || playerId >= m_players.size()) {
        return nullptr;
    }
    return m_players[playerId];
}

int GameLogic::playerCount() const
{
    return m_players.size();
}

void GameLogic::setDieSource(DiceRoller::DieSource source)
{
    m_diceRoller.setDieSource(std::move(source));
}

void GameLogic::handleCardClickedForPurchase(CardId cardId)
{
    auto currentPlayer = m_players[m_currentPlayerId];
    auto cardData = m_bank->findCardById(cardId);

    if (!cardData) {
        return;
    }

    if (cardData->activationValues().contains(0) || cardData->type() == CardType::Landmark) {
        // player clicked on purple card or on landmakr which might be purchased only once (game rules)
        if (currentPlayer->findCardById(cardId)) {
            emit sendCardPurchaseFailed(m_currentPlayerId, cardId, tr("You can purchase this card only once."));
            return;
        }
    }

    if (cardData->price() > currentPlayer->balance()) {
        emit sendCardPurchaseFailed(m_currentPlayerId, cardId, tr("This card is too expensive."));
        return;
    }

    purchaseCard(cardData);
    resetPlayerTurnState();
}

void GameLogic::handleConfigDataReadyToRead()
{
    const int mxBaseCards = 6;
    for (int i = 0; i < mxBaseCards; ++i) {
        emit requestCardData(CardId::WheatField, CardId::Forest, std::make_shared<BankCardsHandler>(m_bank));
        emit requestCardData(CardId::CheeseFactory, CardId::FruitMarket, std::make_shared<BankCardsHandler>(m_bank));
    }
}

void GameLogic::handleCreatePlayers(int playerCount)
{
    for (int playerId = 0; playerId < playerCount; ++playerId) {
        auto player = std::make_shared<Player>(
            QString("Player %1").arg(char(playerId + 'A')),
            playerId
        );

        connect(player.get(), &Player::playerGetsCard, this, &GameLogic::sendPlayerGetsCard);
        connect(player.get(), &Player::playerLoosesCard, this, &GameLogic::sendPlayerLoosesCard);
        connect(player.get(), &Player::playerBalanceChanged, this, &GameLogic::sendPlayerBalanceChanged);

        // Purple cards are available to buy only once for each player (game rules)
        // Landmarks are available to buy only once for each player (game rules)
        emit requestCardData(CardId::Stadium, CardId::BusinessCenter, std::make_shared<BankCardsHandler>(m_bank));
        emit requestCardData(CardId::RailwayStation, CardId::RadioTower, std::make_shared<BankCardsHandler>(m_bank));

        // When the game starts each players gets card starter pack - wheat field & bakery (game rules)
        emit requestCardData(CardId::WheatField, CardId::WheatField, std::make_shared<InitialPlayerCardsHandler>(player));
        emit requestCardData(CardId::Bakery, CardId::Bakery, std::make_shared<InitialPlayerCardsHandler>(player));

        m_players.push_back(player);
    }
}

void GameLogic::handleRollDiceButtonClicked(int diceRollCount)
{
    rollDice(diceRollCount);
}

void GameLogic::handleSkipButtonClicked()
{
    resetPlayerTurnState();
}

void GameLogic::receiveDiceRerollResponse(QVector<int> rollResults, bool confirmed)
{
    if (!confirmed) {
        activatePlayersCards(rollResults);
    }

    // if confirmed
    // wait from player to click roll 1 dice or roll 2 dice buttons again
}

void GameLogic::activatePlayersCards(QVector<int> rollResults)
{
    m_lastRoll = rollResults;
    const int dice1 = rollResults[0];
    const int dice2 = rollResults[1];
    auto& activePlayer = *m_players[m_currentPlayerId];
    const int playerCount = m_players.size();

    // 1. Red cards of the opponents, counterclockwise from the active player,
    //    so the active player pays debts before collecting income (README).
    for (int step = 1; step < playerCount; ++step) {
        const int playerId = (m_currentPlayerId - step + playerCount) % playerCount;
        m_players[playerId]->activateCards(CardColor::Red, m_players, activePlayer, dice1, dice2);
    }

    // 2. Green cards pay only the active player.
    activePlayer.activateCards(CardColor::Green, m_players, activePlayer, dice1, dice2);

    // 3. Blue cards pay every player, in turn order from the active player.
    for (int step = 0; step < playerCount; ++step) {
        const int playerId = (m_currentPlayerId + step) % playerCount;
        m_players[playerId]->activateCards(CardColor::Blue, m_players, activePlayer, dice1, dice2);
    }

    // 4. Purple cards work only on the owner's turn.
    activePlayer.activateCards(CardColor::Purple, m_players, activePlayer, dice1, dice2);

    emit finishIncomeState(m_currentPlayerId);
}

void GameLogic::checkWinCondition()
{
    auto currentPlayer = m_players[m_currentPlayerId];
    auto landmarkCount = std::count_if(m_cardToWinIds.begin(), m_cardToWinIds.end(), [&currentPlayer](auto cardId) {
        return currentPlayer->findCardById(cardId) != nullptr;
    });

    if (m_cardToWinIds.size() == landmarkCount) {
        emit gameWon(m_currentPlayerId);
    }
}

void GameLogic::purchaseCard(std::shared_ptr<Card> card)
{
    m_players[m_currentPlayerId]->deductMoney(card->price());
    m_players[m_currentPlayerId]->addCard(card);
    m_bank->removeCard(card);

    checkWinCondition();
}

void GameLogic::resetPlayerTurnState()
{
    emit finishPurchaseState(m_currentPlayerId);

    // With the Amusement Park a double gives the same player another turn (README).
    const bool rolledDouble = m_lastRoll.size() == 2 && m_lastRoll[1] != 0 && m_lastRoll[0] == m_lastRoll[1];
    const bool takesAnotherTurn = rolledDouble && m_players[m_currentPlayerId]->hasCard(CardId::AmusementPark);
    m_lastRoll.clear();

    if (!takesAnotherTurn) {
        m_currentPlayerId = (m_currentPlayerId + 1) % m_players.size();
    }

    setupCurrentPlayerSpecialAbilities();

    if (m_players[m_currentPlayerId]->hasCard(CardId::RailwayStation) && m_players[m_currentPlayerId]->canRollTwoDice()) {
        m_players[m_currentPlayerId]->setCanRollTwoDice(false);
        emit sendRollTwoDiceAvailable(m_currentPlayerId);
    }

    emit finishWaitState(m_currentPlayerId);
}

void GameLogic::rollDice(int diceRollCount)
{
    const int maxRollNumber = 2;
    const int diceRollPerTryCount = 1;
    QVector<int> rollResults(maxRollNumber, 0);
    for (int i = 0; i < diceRollCount; ++i) {
        rollResults[i] = m_diceRoller.rollDice(diceRollPerTryCount);
    }

    emit sendDiceRollResult(m_currentPlayerId, rollResults);

    auto currentPlayer = m_players[m_currentPlayerId];
    // if player has RadioTower, they can reroll the dice once (game rules)
    if (currentPlayer->hasCard(CardId::RadioTower) && currentPlayer->canRerollDice()) {
        currentPlayer->setCanRerollDice(false);
        emit requestDiceRerollConfirmation(currentPlayer->id(), rollResults);
        return;
    }

    activatePlayersCards(rollResults);
}

void GameLogic::setupCurrentPlayerSpecialAbilities()
{
    // getting back all spent card abilities to use them again (game rules)
    auto currentPlayer = m_players[m_currentPlayerId];
    if (currentPlayer->hasCard(CardId::RadioTower)) {
        currentPlayer->setCanRerollDice(true);
    }
    if (currentPlayer->hasCard(CardId::RailwayStation)) {
        currentPlayer->setCanRollTwoDice(true);
    }
}
