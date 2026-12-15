#include "../include/CBCGBridge.h"

#include "cbcg/bot.h"
#include "cbcg/cards.h"
#include "cbcg/game.h"
#include "cbcg/protocol.h"

#include <algorithm>
#include <type_traits>
#include <variant>
#include <vector>

namespace cbcg::bridge {

namespace {

template <class... Ts>
struct Overloaded : Ts... {
    using Ts::operator()...;
};

template <class To, class From>
constexpr To sameEnum(From value)
{
    static_assert(std::is_same_v<std::underlying_type_t<To>, std::underlying_type_t<From>>);
    return static_cast<To>(value);
}

// The bridge enums repeat the core ones value for value.
static_assert(int(cbcg::Phase::GameOver) == int(Phase::GameOver));
static_assert(int(cbcg::CardColor::Purple) == int(CardColor::Purple));
static_assert(int(cbcg::CardType::Landmark) == int(CardType::Landmark));
static_assert(int(cbcg::RejectReason::InvalidSwap) == int(RejectReason::InvalidSwap));
static_assert(int(cbcg::BotLevel::Hard) == int(BotLevel::Hard));

bool validCard(int card)
{
    return card >= 0 && card < kCardCount;
}

CardId toCard(int card)
{
    return validCard(card) ? static_cast<CardId>(card) : CardId::None;
}

int fromCard(CardId card)
{
    return static_cast<int>(card);
}

Event flatten(const cbcg::Event& event)
{
    return std::visit(Overloaded{
        [](const DiceRolled& e) {
            Event out{ .kind = EventKind::DiceRolled, .player = e.player };
            out.die1 = e.die1;
            out.die2 = e.die2;
            return out;
        },
        [](const RerollOffered& e) {
            return Event{ .kind = EventKind::RerollOffered, .player = e.player };
        },
        [](const CoinsEarned& e) {
            Event out{ .kind = EventKind::CoinsEarned, .player = e.player, .amount = e.amount };
            out.card = fromCard(e.source);
            return out;
        },
        [](const CoinsPaid& e) {
            Event out{ .kind = EventKind::CoinsPaid, .player = e.from, .otherPlayer = e.to, .amount = e.amount };
            out.card = fromCard(e.source);
            return out;
        },
        [](const SwapOffered& e) {
            return Event{ .kind = EventKind::SwapOffered, .player = e.player };
        },
        [](const CardsSwapped& e) {
            Event out{ .kind = EventKind::CardsSwapped, .player = e.player, .otherPlayer = e.opponent };
            out.card = fromCard(e.given);
            out.otherCard = fromCard(e.taken);
            return out;
        },
        [](const CardBought& e) {
            Event out{ .kind = EventKind::CardBought, .player = e.player, .amount = e.price };
            out.card = fromCard(e.card);
            return out;
        },
        [](const BuildStarted& e) {
            return Event{ .kind = EventKind::BuildStarted, .player = e.player };
        },
        [](const TurnStarted& e) {
            Event out{ .kind = EventKind::TurnStarted, .player = e.player };
            out.extraTurn = e.extraTurn;
            return out;
        },
        [](const GameWon& e) {
            return Event{ .kind = EventKind::GameWon, .player = e.player };
        },
        [](const CommandRejected& e) {
            Event out{ .kind = EventKind::Rejected };
            out.reason = sameEnum<RejectReason>(e.reason);
            return out;
        },
    }, event);
}

BotMove flatten(const Command& command)
{
    return std::visit(Overloaded{
        [](const RollDice& c) { return BotMove{ .kind = CommandKind::RollDice, .dice = c.count }; },
        [](const KeepRoll&) { return BotMove{ .kind = CommandKind::KeepRoll }; },
        [](const Reroll&) { return BotMove{ .kind = CommandKind::Reroll }; },
        [](const Buy& c) { return BotMove{ .kind = CommandKind::Buy, .card = fromCard(c.card) }; },
        [](const Pass&) { return BotMove{ .kind = CommandKind::Pass }; },
        [](const SwapCards& c) {
            return BotMove{ .kind = CommandKind::SwapCards, .opponent = c.opponent, .give = fromCard(c.give), .take = fromCard(c.take) };
        },
        [](const DeclineSwap&) { return BotMove{ .kind = CommandKind::DeclineSwap }; },
    }, command);
}

Command unflatten(const BotMove& move)
{
    switch (move.kind) {
    case CommandKind::RollDice: return RollDice{ move.dice };
    case CommandKind::KeepRoll: return KeepRoll{};
    case CommandKind::Reroll: return Reroll{};
    case CommandKind::Buy: return Buy{ toCard(move.card) };
    case CommandKind::Pass: return Pass{};
    case CommandKind::SwapCards: return SwapCards{ move.opponent, toCard(move.give), toCard(move.take) };
    case CommandKind::DeclineSwap: return DeclineSwap{};
    }
    return Pass{};
}

constexpr const char* kCardKeys[kCardCount] = {
    "RailwayStation", "ShoppingMall", "AmusementPark", "RadioTower",
    "WheatField", "AnimalFarm", "Bakery", "Cafe", "Shop", "Forest",
    "Stadium", "TVCenter", "BusinessCenter", "CheeseFactory",
    "FurnitureFactory", "Mine", "Restaurant", "AppleOrchard", "FruitMarket",
};

} // namespace

// ------------------------------------------------------------- the cards ---

int cardCount() { return kCardCount; }
int minPlayers() { return kMinPlayers; }
int maxPlayers() { return kMaxPlayers; }

const char* cardKey(int card)
{
    return validCard(card) ? kCardKeys[card] : "";
}

CardColor cardColor(int card)
{
    return validCard(card) ? sameEnum<CardColor>(cardInfo(toCard(card)).color) : CardColor::Landmark;
}

CardType cardType(int card)
{
    return validCard(card) ? sameEnum<CardType>(cardInfo(toCard(card)).type) : CardType::Landmark;
}

int cardPrice(int card)
{
    return validCard(card) ? cardInfo(toCard(card)).price : 0;
}

int cardRollMin(int card)
{
    return validCard(card) ? cardInfo(toCard(card)).rollMin : 0;
}

int cardRollMax(int card)
{
    return validCard(card) ? cardInfo(toCard(card)).rollMax : 0;
}

bool isLandmark(int card)
{
    return validCard(card) && cbcg::isLandmark(toCard(card));
}

bool isSwappable(int card)
{
    return validCard(card) && !cbcg::isLandmark(toCard(card)) && !cbcg::isMajor(toCard(card));
}

// ----------------------------------------------------------- the texts ---

int protocolVersion()
{
    return protocol::kVersion;
}

std::string encodeMove(const BotMove& move)
{
    return protocol::encode(unflatten(move));
}

BotMove decodeMove(const std::string& text, bool& ok)
{
    const auto command = protocol::decodeCommand(text);
    ok = command.has_value();
    return command ? flatten(*command) : BotMove{};
}

BotMove decodeTurnMove(const std::string& turn, int& player, bool& ok)
{
    const auto decoded = protocol::decodeTurn(turn);
    ok = decoded.has_value();
    player = decoded ? decoded->player : -1;
    return decoded ? flatten(decoded->command) : BotMove{};
}

// --------------------------------------------------------------- a game ---

struct Snapshot::Impl {
    GameState state;
};

BotMove Snapshot::botMove(BotLevel level, std::uint64_t seed) const
{
    if (!m_impl) {
        return BotMove{};
    }
    Bot bot(sameEnum<cbcg::BotLevel>(level), seed);
    return flatten(bot.choose(m_impl->state));
}

struct Session::Impl {
    Impl(int playerCount, std::uint64_t seed)
        : game(std::clamp(playerCount, kMinPlayers, kMaxPlayers), seed)
    {
    }

    int run(const Command& command)
    {
        const int player = game.state().activePlayer;
        const std::vector<cbcg::Event> applied = game.apply(command);
        show(applied);
        const bool rejected = applied.size() == 1 && std::holds_alternative<CommandRejected>(applied.front());
        lastTurn = rejected ? std::string() : protocol::encode(protocol::makeTurn(player, command, applied, game.state()));
        return int(events.size());
    }

    void show(const std::vector<cbcg::Event>& applied)
    {
        events.clear();
        for (const cbcg::Event& event : applied) {
            events.push_back(flatten(event));
        }
    }

    bool isLegal(const Command& command) const
    {
        const std::vector<Command> legal = game.legalCommands();
        return std::find(legal.begin(), legal.end(), command) != legal.end();
    }

    const PlayerState* player(int index) const
    {
        const auto& players = game.state().players;
        return index >= 0 && index < int(players.size()) ? &players[index] : nullptr;
    }

    Game game;
    std::vector<Event> events;
    std::string lastTurn;
    /// The host's dice, once the game follows a host.
    protocol::DiceQueue hostDice;
};

Session::Session(int playerCount, std::uint64_t seed)
    : m_impl(std::make_shared<Impl>(playerCount, seed))
{
}

int Session::rollDice(int count) { return m_impl->run(RollDice{ count }); }
int Session::keepRoll() { return m_impl->run(KeepRoll{}); }
int Session::reroll() { return m_impl->run(Reroll{}); }
int Session::buy(int card) { return m_impl->run(Buy{ toCard(card) }); }
int Session::pass() { return m_impl->run(Pass{}); }
int Session::declineSwap() { return m_impl->run(DeclineSwap{}); }
int Session::play(const BotMove& move) { return m_impl->run(unflatten(move)); }

int Session::swap(int opponent, int give, int take)
{
    return m_impl->run(SwapCards{ opponent, toCard(give), toCard(take) });
}

int Session::eventCount() const
{
    return int(m_impl->events.size());
}

Event Session::event(int index) const
{
    const auto& events = m_impl->events;
    return index >= 0 && index < int(events.size()) ? events[index] : Event{};
}

int Session::playerCount() const { return int(m_impl->game.state().players.size()); }
int Session::activePlayer() const { return m_impl->game.state().activePlayer; }
Phase Session::phase() const { return sameEnum<Phase>(m_impl->game.state().phase); }

int Session::coins(int player) const
{
    const PlayerState* state = m_impl->player(player);
    return state ? state->coins : 0;
}

int Session::cards(int player, int card) const
{
    const PlayerState* state = m_impl->player(player);
    return state && validCard(card) ? state->count(toCard(card)) : 0;
}

int Session::supply(int card) const
{
    return validCard(card) ? m_impl->game.state().supply[card] : 0;
}

int Session::die1() const { return m_impl->game.state().dice[0]; }
int Session::die2() const { return m_impl->game.state().dice[1]; }
bool Session::rerollUsed() const { return m_impl->game.state().rerollUsed; }
int Session::winner() const { return m_impl->game.state().winner.value_or(-1); }

bool Session::canRollTwo() const { return m_impl->isLegal(RollDice{ 2 }); }
bool Session::canBuy(int card) const { return validCard(card) && m_impl->isLegal(Buy{ toCard(card) }); }

bool Session::canSwap(int opponent, int give, int take) const
{
    return validCard(give) && validCard(take) && m_impl->isLegal(SwapCards{ opponent, toCard(give), toCard(take) });
}

Snapshot Session::snapshot() const
{
    Snapshot snapshot;
    snapshot.m_impl = std::make_shared<const Snapshot::Impl>(Snapshot::Impl{ m_impl->game.state() });
    return snapshot;
}

} // namespace cbcg::bridge

namespace cbcg::bridge {

Session Session::clone() const
{
    Session copy = *this;
    copy.m_impl = std::make_shared<Impl>(*m_impl);
    return copy;
}

std::string Session::state() const
{
    return protocol::encode(m_impl->game.state());
}

std::uint64_t Session::stateHash() const
{
    return protocol::stateHash(m_impl->game.state());
}

std::string Session::lastTurn() const
{
    return m_impl->lastTurn;
}

bool Session::followHost(const std::string& text)
{
    auto state = protocol::decodeState(text);
    if (!state) {
        return false;
    }
    m_impl->hostDice.clear();
    m_impl->game = Game(std::move(*state), m_impl->hostDice.source());
    m_impl->events.clear();
    m_impl->lastTurn.clear();
    return true;
}

int Session::replay(const std::string& text)
{
    const auto turn = protocol::decodeTurn(text);
    if (!turn) {
        return -1;
    }
    const auto applied = protocol::replay(m_impl->game, m_impl->hostDice, *turn);
    if (!applied) {
        return -1;
    }
    m_impl->show(*applied);
    m_impl->lastTurn = text;
    return int(m_impl->events.size());
}

} // namespace cbcg::bridge
