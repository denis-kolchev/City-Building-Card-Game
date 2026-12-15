#include "cbcg/game.h"

#include "income.h"

#include <algorithm>
#include <random>
#include <stdexcept>

namespace cbcg {

namespace {

constexpr int kStadiumCoins = 2;
constexpr int kTvCenterCoins = 5;

template <class... Ts>
struct Overloaded : Ts... {
    using Ts::operator()...;
};

int countOfType(const PlayerState& player, CardType type)
{
    int total = 0;
    for (const CardInfo& info : kCards) {
        if (info.type == type) {
            total += player.count(info.id);
        }
    }
    return total;
}

int mallBonus(const PlayerState& owner)
{
    return owner.has(CardId::ShoppingMall) ? 1 : 0;
}

/// What one copy of a red card takes from the active player.
int redAmount(CardId id, const PlayerState& owner)
{
    switch (id) {
    case CardId::Cafe:       return 1 + mallBonus(owner);
    case CardId::Restaurant: return 2 + mallBonus(owner);
    default:                 return 0;
    }
}

/// What one copy of a green or blue card earns from the bank.
int bankAmount(CardId id, const PlayerState& owner)
{
    switch (id) {
    case CardId::WheatField:       return 1;
    case CardId::AnimalFarm:       return 1;
    case CardId::Forest:           return 1;
    case CardId::Mine:             return 5;
    case CardId::AppleOrchard:     return 3;
    case CardId::Bakery:           return 1 + mallBonus(owner);
    case CardId::Shop:             return 3 + mallBonus(owner);
    case CardId::CheeseFactory:    return 3 * countOfType(owner, CardType::Farm);
    case CardId::FurnitureFactory: return 3 * countOfType(owner, CardType::Mining);
    case CardId::FruitMarket:      return 2 * countOfType(owner, CardType::Agricultural);
    default:                       return 0;
    }
}

bool isSwappable(CardId id)
{
    return !isLandmark(id) && !isMajor(id);
}

bool isValidCard(CardId id)
{
    return static_cast<int>(id) >= 0 && static_cast<int>(id) < kCardCount;
}

} // namespace

namespace detail {

template <class E>
void record(std::vector<Event>* events, E event)
{
    if (events) {
        events->push_back(event);
    }
}

void payIncome(GameState& state, std::vector<Event>* events)
{
    auto& players = state.players;
    const int playerCount = int(players.size());
    const int activeId = state.activePlayer;
    const int roll = state.diceTotal();
    PlayerState& active = players[activeId];

    // 1. Red cards of the opponents, counterclockwise from the active player.
    //    The active player pays before collecting any income (README).
    for (int step = 1; step < playerCount; ++step) {
        const int ownerId = (activeId - step + playerCount) % playerCount;
        PlayerState& owner = players[ownerId];
        for (const CardInfo& info : kCards) {
            if (info.color != CardColor::Red || !info.activatesOn(roll) || !owner.has(info.id)) {
                continue;
            }
            const int owed = owner.count(info.id) * redAmount(info.id, owner);
            const int paid = std::min(owed, active.coins);
            active.coins -= paid;
            owner.coins += paid;
            record(events, CoinsPaid{ activeId, ownerId, paid, info.id });
        }
    }

    // 2. Green cards pay the active player.
    for (const CardInfo& info : kCards) {
        if (info.color == CardColor::Green && info.activatesOn(roll) && active.has(info.id)) {
            const int amount = active.count(info.id) * bankAmount(info.id, active);
            active.coins += amount;
            record(events, CoinsEarned{ activeId, amount, info.id });
        }
    }

    // 3. Blue cards pay everyone, in turn order from the active player.
    for (int step = 0; step < playerCount; ++step) {
        const int ownerId = (activeId + step) % playerCount;
        PlayerState& owner = players[ownerId];
        for (const CardInfo& info : kCards) {
            if (info.color == CardColor::Blue && info.activatesOn(roll) && owner.has(info.id)) {
                const int amount = owner.count(info.id) * bankAmount(info.id, owner);
                owner.coins += amount;
                record(events, CoinsEarned{ ownerId, amount, info.id });
            }
        }
    }

    // 4. Purple cards, on the owner's turn only.
    if (cardInfo(CardId::Stadium).activatesOn(roll) && active.has(CardId::Stadium)) {
        for (int step = 1; step < playerCount; ++step) {
            const int payerId = (activeId + step) % playerCount;
            const int paid = std::min(kStadiumCoins, players[payerId].coins);
            players[payerId].coins -= paid;
            active.coins += paid;
            record(events, CoinsPaid{ payerId, activeId, paid, CardId::Stadium });
        }
    }

    if (cardInfo(CardId::TVCenter).activatesOn(roll) && active.has(CardId::TVCenter)) {
        // The richest opponent pays; on a tie, the first one after the active player.
        int richestId = -1;
        for (int step = 1; step < playerCount; ++step) {
            const int id = (activeId + step) % playerCount;
            if (richestId < 0 || players[id].coins > players[richestId].coins) {
                richestId = id;
            }
        }
        const int paid = std::min(kTvCenterCoins, players[richestId].coins);
        players[richestId].coins -= paid;
        active.coins += paid;
        record(events, CoinsPaid{ richestId, activeId, paid, CardId::TVCenter });
    }
}

} // namespace detail

std::string_view toString(RejectReason reason)
{
    switch (reason) {
    case RejectReason::WrongPhase:          return "This action is not available now.";
    case RejectReason::GameOver:            return "The game is over.";
    case RejectReason::InvalidDiceCount:    return "Roll 1 or 2 dice.";
    case RejectReason::NeedsRailwayStation: return "You need the Railway Station to roll 2 dice.";
    case RejectReason::UnknownCard:         return "There is no such card.";
    case RejectReason::SoldOut:             return "There are no copies of this card left.";
    case RejectReason::AlreadyOwned:        return "You can own only one copy of this card.";
    case RejectReason::NotEnoughCoins:      return "This card is too expensive.";
    case RejectReason::InvalidSwap:         return "These cards cannot be swapped.";
    }
    return "Unknown reason.";
}

DieSource randomDice(std::uint64_t seed)
{
    return [engine = std::mt19937_64(seed)]() mutable {
        // Rejection sampling, unlike std::uniform_int_distribution, gives the
        // same dice with every standard library.
        constexpr std::uint64_t kSides = 6;
        constexpr std::uint64_t kLimit = std::mt19937_64::max() - std::mt19937_64::max() % kSides;
        std::uint64_t value = engine();
        while (value >= kLimit) {
            value = engine();
        }
        return int(value % kSides) + 1;
    };
}

Game::Game(int playerCount, std::uint64_t seed)
    : Game(initialState(playerCount), randomDice(seed))
{
}

Game::Game(GameState state, DieSource dieSource)
    : m_state(std::move(state))
    , m_dieSource(std::move(dieSource))
{
    if (!m_dieSource) {
        throw std::invalid_argument("cbcg::Game: no dice");
    }
    if (m_state.players.size() < kMinPlayers || m_state.players.size() > kMaxPlayers) {
        throw std::invalid_argument("cbcg::Game: 2 to 5 players");
    }
}

GameState Game::initialState(int playerCount)
{
    if (playerCount < kMinPlayers || playerCount > kMaxPlayers) {
        throw std::invalid_argument("cbcg::Game: 2 to 5 players");
    }

    GameState state;
    state.players.resize(playerCount);
    for (PlayerState& player : state.players) {
        player.cards[index(CardId::WheatField)] = 1;
        player.cards[index(CardId::Bakery)] = 1;
    }

    for (const CardInfo& info : kCards) {
        if (info.color == CardColor::Landmark) {
            continue;
        }
        state.supply[index(info.id)] = info.color == CardColor::Purple ? playerCount : kEstablishmentSupply;
    }
    return state;
}

std::vector<Event> Game::apply(const Command& command)
{
    std::vector<Event> events;
    const auto reject = [&events](RejectReason reason) {
        events.push_back(CommandRejected{ reason });
        return events;
    };

    if (m_state.phase == Phase::GameOver) {
        return reject(RejectReason::GameOver);
    }

    return std::visit(Overloaded{
        [&](const RollDice& roll) {
            if (m_state.phase != Phase::Roll) {
                return reject(RejectReason::WrongPhase);
            }
            if (roll.count != 1 && roll.count != 2) {
                return reject(RejectReason::InvalidDiceCount);
            }
            if (roll.count == 2 && !m_state.active().has(CardId::RailwayStation)) {
                return reject(RejectReason::NeedsRailwayStation);
            }
            this->roll(roll, events);
            return events;
        },
        [&](const KeepRoll&) {
            if (m_state.phase != Phase::RerollDecision) {
                return reject(RejectReason::WrongPhase);
            }
            collectIncome(events);
            return events;
        },
        [&](const Reroll&) {
            if (m_state.phase != Phase::RerollDecision) {
                return reject(RejectReason::WrongPhase);
            }
            m_state.rerollUsed = true;
            m_state.dice = {};
            m_state.phase = Phase::Roll;
            return events;
        },
        [&](const SwapCards& swap) {
            if (m_state.phase != Phase::BusinessSwap) {
                return reject(RejectReason::WrongPhase);
            }
            if (auto reason = checkSwap(swap)) {
                return reject(*reason);
            }
            PlayerState& active = m_state.players[m_state.activePlayer];
            PlayerState& opponent = m_state.players[swap.opponent];
            --active.cards[index(swap.give)];
            ++opponent.cards[index(swap.give)];
            --opponent.cards[index(swap.take)];
            ++active.cards[index(swap.take)];
            events.push_back(CardsSwapped{ m_state.activePlayer, swap.opponent, swap.give, swap.take });
            finishIncome(events);
            return events;
        },
        [&](const DeclineSwap&) {
            if (m_state.phase != Phase::BusinessSwap) {
                return reject(RejectReason::WrongPhase);
            }
            finishIncome(events);
            return events;
        },
        [&](const Buy& buy) {
            if (m_state.phase != Phase::Build) {
                return reject(RejectReason::WrongPhase);
            }
            if (auto reason = checkBuy(buy.card)) {
                return reject(*reason);
            }
            this->buy(buy.card, events);
            return events;
        },
        [&](const Pass&) {
            if (m_state.phase != Phase::Build) {
                return reject(RejectReason::WrongPhase);
            }
            endTurn(events);
            return events;
        },
    }, command);
}

std::vector<Command> Game::legalCommands() const
{
    std::vector<Command> commands;
    const PlayerState& active = m_state.active();

    switch (m_state.phase) {
    case Phase::Roll:
        commands.push_back(RollDice{ 1 });
        if (active.has(CardId::RailwayStation)) {
            commands.push_back(RollDice{ 2 });
        }
        break;
    case Phase::RerollDecision:
        commands.push_back(KeepRoll{});
        commands.push_back(Reroll{});
        break;
    case Phase::BusinessSwap:
        commands.push_back(DeclineSwap{});
        for (int opponent = 0; opponent < int(m_state.players.size()); ++opponent) {
            for (const CardInfo& give : kCards) {
                for (const CardInfo& take : kCards) {
                    const SwapCards swap{ opponent, give.id, take.id };
                    if (!checkSwap(swap)) {
                        commands.push_back(swap);
                    }
                }
            }
        }
        break;
    case Phase::Build:
        for (const CardInfo& info : kCards) {
            if (!checkBuy(info.id)) {
                commands.push_back(Buy{ info.id });
            }
        }
        commands.push_back(Pass{});
        break;
    case Phase::GameOver:
        break;
    }
    return commands;
}

void Game::roll(const RollDice& command, std::vector<Event>& events)
{
    m_state.dice[0] = rollDie();
    m_state.dice[1] = command.count == 2 ? rollDie() : 0;
    events.push_back(DiceRolled{ m_state.activePlayer, m_state.dice[0], m_state.dice[1] });

    if (m_state.active().has(CardId::RadioTower) && !m_state.rerollUsed) {
        m_state.phase = Phase::RerollDecision;
        events.push_back(RerollOffered{ m_state.activePlayer });
        return;
    }

    collectIncome(events);
}

void Game::collectIncome(std::vector<Event>& events)
{
    detail::payIncome(m_state, &events);

    const int activeId = m_state.activePlayer;
    const PlayerState& active = m_state.active();
    if (cardInfo(CardId::BusinessCenter).activatesOn(m_state.diceTotal()) && active.has(CardId::BusinessCenter)) {
        if (legalSwapExists()) {
            m_state.phase = Phase::BusinessSwap;
            events.push_back(SwapOffered{ activeId });
            return;
        }
    }

    finishIncome(events);
}

void Game::finishIncome(std::vector<Event>& events)
{
    m_state.phase = Phase::Build;
    events.push_back(BuildStarted{ m_state.activePlayer });
}

void Game::buy(CardId card, std::vector<Event>& events)
{
    const int price = cardInfo(card).price;
    PlayerState& active = m_state.players[m_state.activePlayer];
    active.coins -= price;
    ++active.cards[index(card)];
    if (!isLandmark(card)) {
        --m_state.supply[index(card)];
    }
    events.push_back(CardBought{ m_state.activePlayer, card, price });

    const bool allLandmarks = std::all_of(kLandmarks.begin(), kLandmarks.end(), [&active](CardId id) {
        return active.has(id);
    });
    if (allLandmarks) {
        m_state.winner = m_state.activePlayer;
        m_state.phase = Phase::GameOver;
        events.push_back(GameWon{ m_state.activePlayer });
        return;
    }

    endTurn(events);
}

void Game::endTurn(std::vector<Event>& events)
{
    // With the Amusement Park a double gives the same player another turn.
    const bool extraTurn = m_state.rolledDouble() && m_state.active().has(CardId::AmusementPark);
    if (!extraTurn) {
        m_state.activePlayer = (m_state.activePlayer + 1) % int(m_state.players.size());
    }

    m_state.phase = Phase::Roll;
    m_state.dice = {};
    m_state.rerollUsed = false;
    events.push_back(TurnStarted{ m_state.activePlayer, extraTurn });
}

std::optional<RejectReason> Game::checkBuy(CardId card) const
{
    if (!isValidCard(card)) {
        return RejectReason::UnknownCard;
    }

    const PlayerState& active = m_state.active();
    if ((isLandmark(card) || isMajor(card)) && active.has(card)) {
        return RejectReason::AlreadyOwned;
    }
    if (!isLandmark(card) && m_state.supply[index(card)] == 0) {
        return RejectReason::SoldOut;
    }
    if (active.coins < cardInfo(card).price) {
        return RejectReason::NotEnoughCoins;
    }
    return std::nullopt;
}

std::optional<RejectReason> Game::checkSwap(const SwapCards& swap) const
{
    const int playerCount = int(m_state.players.size());
    if (swap.opponent < 0 || swap.opponent >= playerCount || swap.opponent == m_state.activePlayer) {
        return RejectReason::InvalidSwap;
    }
    if (!isValidCard(swap.give) || !isValidCard(swap.take) || swap.give == swap.take) {
        return RejectReason::InvalidSwap;
    }
    if (!isSwappable(swap.give) || !isSwappable(swap.take)) {
        return RejectReason::InvalidSwap;
    }
    if (!m_state.active().has(swap.give) || !m_state.players[swap.opponent].has(swap.take)) {
        return RejectReason::InvalidSwap;
    }
    return std::nullopt;
}

bool Game::legalSwapExists() const
{
    for (int opponent = 0; opponent < int(m_state.players.size()); ++opponent) {
        for (const CardInfo& give : kCards) {
            for (const CardInfo& take : kCards) {
                if (!checkSwap(SwapCards{ opponent, give.id, take.id })) {
                    return true;
                }
            }
        }
    }
    return false;
}

int Game::rollDie()
{
    const int value = m_dieSource();
    if (value < 1 || value > 6) {
        throw std::out_of_range("cbcg::Game: a die shows 1 to 6");
    }
    return value;
}

} // namespace cbcg
