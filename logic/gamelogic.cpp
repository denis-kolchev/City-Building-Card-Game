#include "gamelogic.h"

#include <QDebug>
#include <QRandomGenerator>

namespace {

template <class... Ts>
struct Overloaded : Ts... {
    using Ts::operator()...;
};

QString playerName(int playerId)
{
    return QString("Player %1").arg(QChar('A' + playerId));
}

} // namespace

GameLogic::GameLogic(QObject *parent)
    : QObject(parent)
{
}

GameLogic::~GameLogic() = default;

void GameLogic::setCardCatalog(CardCatalog catalog)
{
    m_catalog = std::move(catalog);
}

void GameLogic::startGame(cbcg::GameState state, cbcg::DieSource dieSource)
{
    if (!dieSource) {
        dieSource = cbcg::randomDice(QRandomGenerator::global()->generate64());
    }
    m_game = std::make_unique<cbcg::Game>(std::move(state), std::move(dieSource));

    const auto& s = m_game->state();

    // The market, then each landmark once: the windows show one of each per player.
    for (const cbcg::CardInfo& info : cbcg::kCards) {
        if (cbcg::isLandmark(info.id)) {
            emit sendBankGetsCard(card(info.id));
            continue;
        }
        for (int i = 0; i < s.supply[cbcg::index(info.id)]; ++i) {
            emit sendBankGetsCard(card(info.id));
        }
    }

    for (int playerId = 0; playerId < int(s.players.size()); ++playerId) {
        for (const cbcg::CardInfo& info : cbcg::kCards) {
            for (int i = 0; i < s.players[playerId].count(info.id); ++i) {
                emit sendPlayerGetsCard(playerId, card(info.id));
            }
        }
    }

    m_shownCoins.clear();
    for (int playerId = 0; playerId < int(s.players.size()); ++playerId) {
        m_shownCoins.push_back(s.players[playerId].coins);
        emit sendPlayerBalanceChanged(playerId, s.players[playerId].coins);
    }

    if (s.active().has(CardId::RailwayStation)) {
        emit sendRollTwoDiceAvailable(s.activePlayer);
    }
}

const cbcg::GameState* GameLogic::state() const
{
    return m_game ? &m_game->state() : nullptr;
}

int GameLogic::currentPlayerId() const
{
    return m_game ? m_game->state().activePlayer : 0;
}

std::shared_ptr<Card> GameLogic::card(CardId cardId) const
{
    if (auto found = m_catalog.value(cardId)) {
        return found;
    }

    // No texts for this card: show its number and the data of the rules.
    const auto& info = cbcg::cardInfo(cardId);
    return std::make_shared<Card>(QString("Card %1").arg(cbcg::index(cardId)), QString(), QString(),
                                  displayActivationValues(cardId), displayCardType(cardId), 0,
                                  info.price, cardId);
}

void GameLogic::handleCardClickedForPurchase(CardId cardId)
{
    apply(cbcg::Buy{ cardId });
}

void GameLogic::handleCreatePlayers(int playerCount)
{
    startGame(cbcg::Game::initialState(playerCount));
}

void GameLogic::handleRollDiceButtonClicked(int diceRollCount)
{
    apply(cbcg::RollDice{ diceRollCount });
}

void GameLogic::handleSkipButtonClicked()
{
    apply(cbcg::Pass{});
}

void GameLogic::receiveDiceRerollResponse(QVector<int> rollResults, bool confirmed)
{
    Q_UNUSED(rollResults);
    // After a reroll the player clicks a roll button again.
    apply(confirmed ? cbcg::Command{ cbcg::Reroll{} } : cbcg::Command{ cbcg::KeepRoll{} });
}

void GameLogic::receiveBusinessSwapChoice(int optionIndex)
{
    if (optionIndex >= 1 && optionIndex <= m_swapOptions.size()) {
        apply(m_swapOptions[optionIndex - 1]);
    } else {
        apply(cbcg::DeclineSwap{});
    }
}

void GameLogic::apply(const cbcg::Command& command)
{
    if (!m_game) {
        qWarning() << "GameLogic: the game has not started";
        return;
    }

    const int playerBefore = m_game->state().activePlayer;
    const auto events = m_game->apply(command);
    for (const cbcg::Event& event : events) {
        handleEvent(event, command, playerBefore);
    }
    emitBalanceChanges();
}

void GameLogic::handleEvent(const cbcg::Event& event, const cbcg::Command& command, int playerBefore)
{
    std::visit(Overloaded{
        [&](const cbcg::DiceRolled& e) {
            emit sendDiceRollResult(e.player, { e.die1, e.die2 });
        },
        [&](const cbcg::RerollOffered& e) {
            emitBalanceChanges();
            const auto& dice = m_game->state().dice;
            emit requestDiceRerollConfirmation(e.player, { dice[0], dice[1] });
        },
        [&](const cbcg::CoinsEarned& e) {
            qDebug() << "---" << card(e.source)->title() << "-" << playerName(e.player) << "earns" << e.amount;
        },
        [&](const cbcg::CoinsPaid& e) {
            qDebug() << "---" << card(e.source)->title() << "-" << playerName(e.from) << "pays" << e.amount
                     << "to" << playerName(e.to);
        },
        [&](const cbcg::SwapOffered& e) {
            emitBalanceChanges();
            offerBusinessSwap(e.player);
        },
        [&](const cbcg::CardsSwapped& e) {
            emit sendPlayerLoosesCard(e.player, card(e.given));
            emit sendPlayerGetsCard(e.opponent, card(e.given));
            emit sendPlayerLoosesCard(e.opponent, card(e.taken));
            emit sendPlayerGetsCard(e.player, card(e.taken));
        },
        [&](const cbcg::CardBought& e) {
            emit sendBankLoosesCard(card(e.card));
            emit sendPlayerGetsCard(e.player, card(e.card));
        },
        [&](const cbcg::BuildStarted& e) {
            emitBalanceChanges();
            emit finishIncomeState(e.player);
        },
        [&](const cbcg::TurnStarted& e) {
            emitBalanceChanges();
            emit finishPurchaseState(playerBefore);
            if (m_game->state().players[e.player].has(CardId::RailwayStation)) {
                emit sendRollTwoDiceAvailable(e.player);
            }
            emit finishWaitState(e.player);
        },
        [&](const cbcg::GameWon& e) {
            emitBalanceChanges();
            emit gameWon(e.player);
        },
        [&](const cbcg::CommandRejected& e) {
            const QString message = QString::fromUtf8(cbcg::toString(e.reason).data(),
                                                      qsizetype(cbcg::toString(e.reason).size()));
            if (const auto* buy = std::get_if<cbcg::Buy>(&command)) {
                emit sendCardPurchaseFailed(playerBefore, buy->card, tr(message.toUtf8().constData()));
            } else {
                qWarning() << "GameLogic: command rejected:" << message;
            }
        },
    }, event);
}

void GameLogic::emitBalanceChanges()
{
    const auto& players = m_game->state().players;
    for (int playerId = 0; playerId < int(players.size()); ++playerId) {
        if (m_shownCoins[playerId] != players[playerId].coins) {
            m_shownCoins[playerId] = players[playerId].coins;
            emit sendPlayerBalanceChanged(playerId, players[playerId].coins);
        }
    }
}

void GameLogic::offerBusinessSwap(int playerId)
{
    m_swapOptions.clear();
    QStringList options{ tr("Keep my cards") };
    for (const cbcg::Command& command : m_game->legalCommands()) {
        if (const auto* swap = std::get_if<cbcg::SwapCards>(&command)) {
            m_swapOptions.push_back(*swap);
            options << tr("Give %1 to %2 for %3")
                           .arg(card(swap->give)->title(), playerName(swap->opponent), card(swap->take)->title());
        }
    }
    emit requestBusinessSwap(playerId, options);
}
