#include "gamesession.h"

#include <QPointer>
#include <QRandomGenerator>
#include <QTimer>

#include <algorithm>

namespace {

template <class... Ts>
struct Overloaded : Ts... {
    using Ts::operator()...;
};

bool isSwappable(CardId id)
{
    return !cbcg::isLandmark(id) && !cbcg::isMajor(id);
}

} // namespace

GameSession::GameSession(QObject *parent)
    : QObject(parent)
    , m_botTimer(new QTimer(this))
{
    m_botTimer->setSingleShot(true);
    connect(m_botTimer, &QTimer::timeout, this, &GameSession::startBotThinking);
    // One bot thinks at a time; a Hard bot plays many games in its head.
    m_botThreads.setMaxThreadCount(1);
}

GameSession::~GameSession()
{
    m_botTimer->stop();
    ++m_botRequest;
    m_botThreads.waitForDone();
}

QString GameSession::coinsText(int amount)
{
    return amount == 1 ? tr("1 coin") : tr("%1 coins").arg(amount);
}

QString GameSession::botName(BotLevel level)
{
    switch (level) {
    case BotLevel::Easy: return tr("Easy Bot");
    case BotLevel::Normal: return tr("Normal Bot");
    case BotLevel::Hard: return tr("Hard Bot");
    }
    return tr("Bot");
}

QString GameSession::defaultName(int index)
{
    return tr("Player %1").arg(index + 1);
}

// ---------------------------------------------------------------- cards ---

void GameSession::setCardCatalog(CardCatalog catalog)
{
    m_catalog = std::move(catalog);
}

std::shared_ptr<Card> GameSession::card(CardId id) const
{
    if (auto found = m_catalog.value(id)) {
        return found;
    }
    const auto& info = cbcg::cardInfo(id);
    return std::make_shared<Card>(QString("Card %1").arg(cbcg::index(id)), QString(), QString(),
                                  displayActivationValues(id), displayCardType(id), 0, info.price, id);
}

QString GameSession::cardName(CardId id) const
{
    if (cbcg::index(id) < 0 || cbcg::index(id) >= cbcg::kCardCount) {
        return {};
    }
    return card(id)->title();
}

// ---------------------------------------------------------------- setup ---

void GameSession::start(const QVector<Seat>& seats)
{
    start(seats, QRandomGenerator::global()->generate64());
}

void GameSession::start(const QVector<Seat>& seats, quint64 seed)
{
    const int count = std::clamp(int(seats.size()), int(kMinPlayers), int(kMaxPlayers));
    start(cbcg::Game::initialState(count), seats, cbcg::randomDice(seed));
}

void GameSession::start(cbcg::GameState state, const QVector<Seat>& seats, cbcg::DieSource dice)
{
    stopBots();
    m_game = std::make_unique<cbcg::Game>(std::move(state), std::move(dice));

    m_players.clear();
    for (int index = 0; index < int(m_game->state().players.size()); ++index) {
        const Seat seat = index < seats.size() ? seats[index] : Seat{};
        const QString name = seat.name.trimmed();
        m_players.push_back({ index, name.isEmpty() ? defaultName(index) : name, seat.bot });
    }

    m_log.clear();
    m_notice.clear();
    m_rollCount = 0;
    m_flight.reset();
    refresh();

    emit gameStarted();
    if (const Player* player = active()) {
        append(LogEntry::Style::Turn, tr("%1's turn").arg(player->name));
    }
    emit changed();
    scheduleBotMove();
}

void GameSession::leave()
{
    stopBots();
    m_game.reset();
    m_flight.reset();
    emit gameLeft();
    emit changed();
}

// ---------------------------------------------------------------- state ---

const cbcg::GameState& GameSession::state() const
{
    Q_ASSERT(m_game);
    return m_game->state();
}

int GameSession::activePlayer() const
{
    return m_game ? m_game->state().activePlayer : 0;
}

const GameSession::Player* GameSession::active() const
{
    const int index = activePlayer();
    return m_game && index >= 0 && index < m_players.size() ? &m_players[index] : nullptr;
}

cbcg::Phase GameSession::phase() const
{
    return m_game ? m_game->state().phase : cbcg::Phase::Roll;
}

int GameSession::coins(int player) const
{
    if (!m_game || player < 0 || player >= int(m_game->state().players.size())) {
        return 0;
    }
    return m_game->state().players[player].coins;
}

int GameSession::count(int player, CardId card) const
{
    if (!m_game || player < 0 || player >= int(m_game->state().players.size())) {
        return 0;
    }
    return m_game->state().players[player].count(card);
}

int GameSession::landmarksBuilt(int player) const
{
    int built = 0;
    for (CardId landmark : cbcg::kLandmarks) {
        built += count(player, landmark) > 0 ? 1 : 0;
    }
    return built;
}

int GameSession::supply(CardId card) const
{
    return m_game ? m_game->state().supply[cbcg::index(card)] : 0;
}

QVector<int> GameSession::dice() const
{
    if (!m_game || m_game->state().dice[0] == 0) {
        return {};
    }
    const auto& dice = m_game->state().dice;
    return dice[1] == 0 ? QVector<int>{ dice[0] } : QVector<int>{ dice[0], dice[1] };
}

int GameSession::diceTotal() const
{
    return m_game ? m_game->state().diceTotal() : 0;
}

std::optional<int> GameSession::winner() const
{
    return m_game ? m_game->state().winner : std::nullopt;
}

bool GameSession::canRollTwo() const
{
    return m_canRollTwo;
}

bool GameSession::isHumanTurn() const
{
    const Player* player = active();
    return player && phase() != cbcg::Phase::GameOver && !player->isBot();
}

bool GameSession::isActivated(CardId card, int player) const
{
    if (!m_game || dice().isEmpty() || phase() == cbcg::Phase::Roll || cbcg::isLandmark(card)) {
        return false;
    }
    if (!cbcg::cardInfo(card).activatesOn(diceTotal())) {
        return false;
    }
    const bool isActive = player == activePlayer() && phase() != cbcg::Phase::GameOver;
    switch (cbcg::cardInfo(card).color) {
    case cbcg::CardColor::Blue: return true;
    case cbcg::CardColor::Green:
    case cbcg::CardColor::Purple: return isActive;
    case cbcg::CardColor::Red: return !isActive;
    case cbcg::CardColor::Landmark: return false;
    }
    return false;
}

// --------------------------------------------------------------- flight ---

int GameSession::shownCount(CardId card, int player) const
{
    const int owned = count(player, card);
    if (!m_flight || m_flight->player != player || m_flight->card != card) {
        return owned;
    }
    return std::max(owned - 1, 0);
}

void GameSession::land(int flightId)
{
    if (!m_flight || m_flight->id != flightId) {
        return;
    }
    const Flight landed = *m_flight;
    m_flight.reset();
    emit changed();
    emit cardLanded(landed.player, landed.card);
}

// ------------------------------------------------------------- commands ---

void GameSession::rollDice(int count)
{
    run(cbcg::RollDice{ count });
}

void GameSession::keepRoll()
{
    if (const Player* player = active(); player && phase() == cbcg::Phase::RerollDecision) {
        append(LogEntry::Style::Dice, tr("%1 keeps the roll").arg(player->name));
    }
    run(cbcg::KeepRoll{});
}

void GameSession::reroll()
{
    const int diceCount = std::max(int(dice().size()), 1);
    rerollOnly();
    if (phase() == cbcg::Phase::Roll) {
        rollDice(diceCount);
    }
}

void GameSession::rerollOnly()
{
    if (const Player* player = active(); player && phase() == cbcg::Phase::RerollDecision) {
        append(LogEntry::Style::Dice, tr("%1 rolls again").arg(player->name));
    }
    run(cbcg::Reroll{});
}

void GameSession::buy(CardId card)
{
    run(cbcg::Buy{ card });
}

void GameSession::pass()
{
    if (const Player* player = active(); player && phase() == cbcg::Phase::Build) {
        append(LogEntry::Style::Build, tr("%1 builds nothing").arg(player->name));
    }
    run(cbcg::Pass{});
}

void GameSession::swap(const SwapChoice& choice)
{
    run(cbcg::SwapCards{ choice.opponent, choice.give, choice.take });
}

void GameSession::declineSwap()
{
    run(cbcg::DeclineSwap{});
}

void GameSession::run(const cbcg::Command& command)
{
    if (!m_game) {
        return;
    }
    m_notice.clear();
    const auto events = m_game->apply(command);
    refresh();
    for (const cbcg::Event& event : events) {
        handle(event);
    }
    emit changed();
    if (m_flight) {
        emit flightStarted(m_flight->id, m_flight->player, m_flight->card);
    }
    scheduleBotMove();
}

// ------------------------------------------------------------------ bots ---

void GameSession::scheduleBotMove()
{
    stopBots();
    const Player* player = active();
    if (!m_game || phase() == cbcg::Phase::GameOver || !player || !player->isBot()) {
        return;
    }
    m_botTimer->start(std::max(m_botDelay, 0));
}

void GameSession::stopBots()
{
    m_botTimer->stop();
    ++m_botRequest;
    if (m_botThinking) {
        m_botThinking = false;
        emit changed();
    }
}

void GameSession::startBotThinking()
{
    const Player* player = active();
    if (!m_game || !player || !player->bot) {
        return;
    }

    m_botThinking = true;
    emit changed();

    // A frozen copy of the game: the bot never touches the running one.
    const int request = m_botRequest;
    const cbcg::GameState snapshot = m_game->state();
    const BotLevel level = *player->bot;
    const quint64 seed = QRandomGenerator::global()->generate64();
    QPointer<GameSession> self(this);

    m_botThreads.start([self, request, snapshot, level, seed]() {
        cbcg::Bot bot(level, seed);
        const cbcg::Command move = bot.choose(snapshot);
        // The destructor waits for this thread, so the session outlives it.
        QMetaObject::invokeMethod(self.data(), [self, request, move]() {
            if (self && self->m_botRequest == request) {
                self->m_botThinking = false;
                self->playBotMove(move);
            }
        }, Qt::QueuedConnection);
    });
}

void GameSession::playBotMove(const cbcg::Command& command)
{
    std::visit(Overloaded{
        [&](const cbcg::RollDice& roll) { rollDice(roll.count); },
        [&](const cbcg::KeepRoll&) { keepRoll(); },
        [&](const cbcg::Reroll&) { rerollOnly(); },
        [&](const cbcg::Buy& buy) { this->buy(buy.card); },
        [&](const cbcg::Pass&) { pass(); },
        [&](const cbcg::SwapCards& swap) { run(swap); },
        [&](const cbcg::DeclineSwap&) { declineSwap(); },
    }, command);
}

// ---------------------------------------------------------------- events ---

void GameSession::handle(const cbcg::Event& event)
{
    using Style = LogEntry::Style;

    std::visit(Overloaded{
        [&](const cbcg::DiceRolled& e) {
            ++m_rollCount;
            if (e.die2 == 0) {
                append(Style::Dice, tr("%1 rolls %2").arg(playerName(e.player)).arg(e.die1));
            } else {
                append(Style::Dice, tr("%1 rolls %2 + %3 = %4")
                                        .arg(playerName(e.player)).arg(e.die1).arg(e.die2).arg(e.die1 + e.die2));
            }
            emit diceRolled();
        },
        [&](const cbcg::RerollOffered& e) {
            append(Style::Dice, tr("%1 may reroll (Radio Tower)").arg(playerName(e.player)));
        },
        [&](const cbcg::CoinsEarned& e) {
            if (e.amount > 0) {
                append(Style::Income, tr("%1 gets %2 from %3")
                                          .arg(playerName(e.player), coinsText(e.amount), cardName(e.source)));
            }
        },
        [&](const cbcg::CoinsPaid& e) {
            append(Style::Payment, tr("%1 pays %2 %3 for %4")
                                       .arg(playerName(e.from), playerName(e.to), coinsText(e.amount),
                                            cardName(e.source)));
        },
        [&](const cbcg::SwapOffered& e) {
            append(Style::Swap, tr("%1 may swap establishments (Business Center)").arg(playerName(e.player)));
        },
        [&](const cbcg::CardsSwapped& e) {
            append(Style::Swap, tr("%1 gives %2 to %3 for %4")
                                    .arg(playerName(e.player), cardName(e.given), playerName(e.opponent),
                                         cardName(e.taken)));
        },
        [&](const cbcg::CardBought& e) {
            append(Style::Build, tr("%1 builds %2 for %3")
                                     .arg(playerName(e.player), cardName(e.card), coinsText(e.price)));
            m_flight = Flight{ m_nextFlightId++, e.player, e.card };
        },
        [&](const cbcg::BuildStarted&) {},
        [&](const cbcg::TurnStarted& e) {
            if (e.extraTurn) {
                append(Style::Turn, tr("%1 takes another turn (Amusement Park)").arg(playerName(e.player)));
            } else {
                append(Style::Turn, tr("%1's turn").arg(playerName(e.player)));
            }
        },
        [&](const cbcg::GameWon& e) {
            append(Style::Win, tr("%1 wins!").arg(playerName(e.player)));
        },
        [&](const cbcg::CommandRejected& e) {
            m_notice = rejectText(e.reason);
            append(Style::Warning, m_notice);
        },
    }, event);
}

QString GameSession::rejectText(cbcg::RejectReason reason)
{
    switch (reason) {
    case cbcg::RejectReason::WrongPhase: return tr("This action is not available now.");
    case cbcg::RejectReason::GameOver: return tr("The game is over.");
    case cbcg::RejectReason::InvalidDiceCount: return tr("Roll 1 or 2 dice.");
    case cbcg::RejectReason::NeedsRailwayStation: return tr("You need the Railway Station to roll 2 dice.");
    case cbcg::RejectReason::UnknownCard: return tr("There is no such card.");
    case cbcg::RejectReason::SoldOut: return tr("There are no copies of this card left.");
    case cbcg::RejectReason::AlreadyOwned: return tr("You can own only one copy of this card.");
    case cbcg::RejectReason::NotEnoughCoins: return tr("This card is too expensive.");
    case cbcg::RejectReason::InvalidSwap: return tr("These cards cannot be swapped.");
    }
    return tr("This action is not available now.");
}

QString GameSession::playerName(int player) const
{
    return player >= 0 && player < m_players.size() ? m_players[player].name : QString();
}

void GameSession::append(LogEntry::Style style, const QString& text)
{
    m_log.push_back({ m_nextLogId++, style, text });
    emit logAppended(m_log.back());
}

/// What the active player may do now, from the commands the rules accept.
void GameSession::refresh()
{
    m_buyable.clear();
    m_swapChoices.clear();
    m_canRollTwo = false;
    if (!m_game) {
        return;
    }

    for (const cbcg::Command& command : m_game->legalCommands()) {
        if (const auto* buy = std::get_if<cbcg::Buy>(&command)) {
            m_buyable.insert(buy->card);
        } else if (const auto* roll = std::get_if<cbcg::RollDice>(&command)) {
            m_canRollTwo = m_canRollTwo || roll->count == 2;
        } else if (const auto* swap = std::get_if<cbcg::SwapCards>(&command)) {
            if (isSwappable(swap->give) && isSwappable(swap->take)) {
                m_swapChoices.push_back({ swap->opponent, swap->give, swap->take });
            }
        }
    }
}
