#ifndef GAMELOGIC_H
#define GAMELOGIC_H

/**
 * @brief The GameLogic class
 * Connects the Qt interface to the rules in core/ (cbcg::Game): it turns
 * button clicks into commands, and the events of the rules into the signals
 * the windows listen to. It has no rules of its own.
 */

#include "../carddataconfigreader.h"

#include <cbcg/game.h>

#include <QObject>
#include <QStringList>
#include <QVector>

#include <memory>

class GameLogic : public QObject
{
    Q_OBJECT

public:
    explicit GameLogic(QObject *parent = nullptr);

    ~GameLogic() override;

    /// Texts and pictures for the signals that carry cards.
    void setCardCatalog(CardCatalog catalog);

    /// Starts from any state; the dice are random when dieSource is empty.
    /// handleCreatePlayers() calls it with the initial state.
    void startGame(cbcg::GameState state, cbcg::DieSource dieSource = {});

    /// nullptr before the game starts.
    const cbcg::GameState* state() const;

    int currentPlayerId() const;

    std::shared_ptr<Card> card(CardId cardId) const;

signals:
    void gameWon(int playerId);

    void requestDiceRerollConfirmation(int playerId, QVector<int> rools);

    /// Business Center: options[0] keeps the cards; answer with receiveBusinessSwapChoice.
    void requestBusinessSwap(int playerId, QStringList options);

    void sendBankGetsCard(std::shared_ptr<Card> card);

    void sendBankLoosesCard(std::shared_ptr<Card> card);

    void sendCardPurchaseFailed(int playerId, CardId cardId, QString message);

    void sendDiceRollResult(int playerId, QVector<int> rolls);

    void sendPlayerBalanceChanged(int playerId, int balance);

    void sendPlayerGetsCard(int playerId, std::shared_ptr<Card> card);

    void sendPlayerLoosesCard(int playerId, std::shared_ptr<Card> card);

    void sendRollTwoDiceAvailable(int playerId);

    void switchToPlayerTurn(int playerId);

    void finishIncomeState(int playerId);

    void finishPurchaseState(int playerId);

    void finishWaitState(int playerId);

public slots:
    void handleCardClickedForPurchase(CardId cardId);

    void handleCreatePlayers(int playerCount);

    void handleRollDiceButtonClicked(int diceRollCount);

    void handleSkipButtonClicked();

    void receiveDiceRerollResponse(QVector<int> rollResults, bool confirmed);

    void receiveBusinessSwapChoice(int optionIndex);

private:
    void apply(const cbcg::Command& command);

    void handleEvent(const cbcg::Event& event, const cbcg::Command& command, int playerBefore);

    void emitBalanceChanges();

    void offerBusinessSwap(int playerId);

private:
    CardCatalog m_catalog;
    std::unique_ptr<cbcg::Game> m_game;
    QVector<int> m_shownCoins;
    QVector<cbcg::SwapCards> m_swapOptions;
};

#endif // GAMELOGIC_H
