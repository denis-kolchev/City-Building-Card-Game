#include "cbcg/protocol.h"

#include <charconv>
#include <limits>
#include <stdexcept>
#include <system_error>

namespace cbcg::protocol {

namespace {

template <class... Fs>
struct Overloaded : Fs... {
    using Fs::operator()...;
};
template <class... Fs>
Overloaded(Fs...) -> Overloaded<Fs...>;

// ---------------------------------------------------------------- writing ---

class Writer {
public:
    Writer& word(std::string_view text)
    {
        if (!m_text.empty()) {
            m_text += ' ';
        }
        m_text += text;
        return *this;
    }

    Writer& number(int value) { return word(std::to_string(value)); }

    Writer& card(CardId card) { return number(index(card)); }

    Writer& hex(std::uint64_t value)
    {
        char digits[16];
        for (int i = 15; i >= 0; --i) {
            digits[i] = "0123456789abcdef"[value & 0xf];
            value >>= 4;
        }
        return word(std::string_view(digits, 16));
    }

    Writer& command(const Command& command)
    {
        std::visit(Overloaded{
            [this](const RollDice& roll) { word("roll").number(roll.count); },
            [this](const KeepRoll&) { word("keep"); },
            [this](const Reroll&) { word("reroll"); },
            [this](const Buy& buy) { word("buy").card(buy.card); },
            [this](const Pass&) { word("pass"); },
            [this](const SwapCards& swap) { word("swap").number(swap.opponent).card(swap.give).card(swap.take); },
            [this](const DeclineSwap&) { word("decline"); },
        }, command);
        return *this;
    }

    std::string take() { return std::move(m_text); }

private:
    std::string m_text;
};

// ---------------------------------------------------------------- reading ---

/// The tokens of one line. Any mistake makes it fail for good: check ok() at the end.
class Reader {
public:
    explicit Reader(std::string_view text)
    {
        if (text.empty()) {
            return;
        }
        std::size_t start = 0;
        while (true) {
            const std::size_t end = text.find(' ', start);
            const std::string_view token = text.substr(start, end == std::string_view::npos ? end : end - start);
            if (token.empty()) {
                m_ok = false; // two spaces in a row, or one at an end
                return;
            }
            m_tokens.push_back(token);
            if (end == std::string_view::npos) {
                return;
            }
            start = end + 1;
        }
    }

    bool ok() const { return m_ok; }
    bool atEnd() const { return m_next == m_tokens.size(); }
    /// Everything was read, and read well.
    bool done() const { return m_ok && atEnd(); }

    std::string_view word()
    {
        if (!m_ok || atEnd()) {
            m_ok = false;
            return {};
        }
        return m_tokens[m_next++];
    }

    int number(int min, int max)
    {
        const std::string_view text = word();
        int value = 0;
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
        if (!m_ok || error != std::errc{} || end != text.data() + text.size() || value < min || value > max) {
            m_ok = false;
            return min;
        }
        return value;
    }

    CardId card() { return CardId(number(0, kCardCount - 1)); }

    std::uint64_t hex()
    {
        const std::string_view text = word();
        std::uint64_t value = 0;
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value, 16);
        if (!m_ok || text.size() != 16 || error != std::errc{} || end != text.data() + text.size()) {
            m_ok = false;
            return 0;
        }
        return value;
    }

    std::optional<Command> command()
    {
        const std::string_view name = word();
        if (!m_ok) {
            return std::nullopt;
        }

        Command command;
        if (name == "roll") {
            command = RollDice{ number(1, 2) };
        } else if (name == "keep") {
            command = KeepRoll{};
        } else if (name == "reroll") {
            command = Reroll{};
        } else if (name == "buy") {
            command = Buy{ card() };
        } else if (name == "pass") {
            command = Pass{};
        } else if (name == "swap") {
            SwapCards swap;
            swap.opponent = number(0, kMaxPlayers - 1);
            swap.give = card();
            swap.take = card();
            command = swap;
        } else if (name == "decline") {
            command = DeclineSwap{};
        } else {
            m_ok = false;
        }

        if (!m_ok) {
            return std::nullopt;
        }
        return command;
    }

private:
    std::vector<std::string_view> m_tokens;
    std::size_t m_next = 0;
    bool m_ok = true;
};

constexpr int kMaxCount = 99;
constexpr int kMaxCoins = std::numeric_limits<int>::max();
constexpr int kLastPhase = int(Phase::GameOver);

} // namespace

// ------------------------------------------------------------- commands ---

std::string encode(const Command& command)
{
    return Writer().command(command).take();
}

std::optional<Command> decodeCommand(std::string_view text)
{
    Reader reader(text);
    auto command = reader.command();
    if (!command || !reader.done()) {
        return std::nullopt;
    }
    return command;
}

int diceThrownBy(const Command& command)
{
    if (const RollDice* roll = std::get_if<RollDice>(&command); roll && (roll->count == 1 || roll->count == 2)) {
        return roll->count;
    }
    return 0;
}

// ---------------------------------------------------------------- state ---

std::string encode(const GameState& state)
{
    Writer writer;
    writer.number(int(state.players.size()))
        .number(state.activePlayer)
        .number(int(state.phase))
        .number(state.dice[0])
        .number(state.dice[1])
        .number(state.rerollUsed ? 1 : 0)
        .number(state.winner.value_or(-1));
    for (int count : state.supply) {
        writer.number(count);
    }
    for (const PlayerState& player : state.players) {
        writer.number(player.coins);
        for (int count : player.cards) {
            writer.number(count);
        }
    }
    return writer.take();
}

std::optional<GameState> decodeState(std::string_view text)
{
    Reader reader(text);
    GameState state;

    const int playerCount = reader.number(kMinPlayers, kMaxPlayers);
    state.players.resize(std::size_t(playerCount));
    state.activePlayer = reader.number(0, playerCount - 1);
    state.phase = Phase(reader.number(0, kLastPhase));
    state.dice[0] = reader.number(0, 6);
    state.dice[1] = reader.number(0, 6);
    state.rerollUsed = reader.number(0, 1) == 1;
    if (const int winner = reader.number(-1, playerCount - 1); winner >= 0) {
        state.winner = winner;
    }
    for (int& count : state.supply) {
        count = reader.number(0, kMaxCount);
    }
    for (PlayerState& player : state.players) {
        player.coins = reader.number(0, kMaxCoins);
        for (const CardInfo& info : kCards) {
            player.cards[index(info.id)] = reader.number(0, isLandmark(info.id) ? 1 : kMaxCount);
        }
    }

    if (!reader.done()) {
        return std::nullopt;
    }
    return state;
}

std::uint64_t stateHash(const GameState& state)
{
    // FNV-1a over the text, which is the same on every platform.
    std::uint64_t hash = 0xcbf29ce484222325ull;
    for (const char c : encode(state)) {
        hash ^= static_cast<unsigned char>(c);
        hash *= 0x100000001b3ull;
    }
    return hash;
}

// ----------------------------------------------------------------- turn ---

std::string encode(const Turn& turn)
{
    Writer writer;
    writer.number(turn.player).hex(turn.hash).number(int(turn.dice.size()));
    for (int die : turn.dice) {
        writer.number(die);
    }
    return writer.command(turn.command).take();
}

std::optional<Turn> decodeTurn(std::string_view text)
{
    Reader reader(text);
    Turn turn;
    turn.player = reader.number(0, kMaxPlayers - 1);
    turn.hash = reader.hex();
    const int dieCount = reader.number(0, 2);
    for (int i = 0; i < dieCount && reader.ok(); ++i) {
        turn.dice.push_back(reader.number(1, 6));
    }
    const auto command = reader.command();
    if (!command || !reader.done()) {
        return std::nullopt;
    }
    turn.command = *command;
    if (int(turn.dice.size()) != diceThrownBy(turn.command)) {
        return std::nullopt;
    }
    return turn;
}

std::vector<int> diceThrown(const std::vector<Event>& events)
{
    std::vector<int> dice;
    for (const Event& event : events) {
        if (const DiceRolled* rolled = std::get_if<DiceRolled>(&event)) {
            dice.push_back(rolled->die1);
            if (rolled->die2 != 0) {
                dice.push_back(rolled->die2);
            }
        }
    }
    return dice;
}

Turn makeTurn(int player, const Command& command, const std::vector<Event>& events, const GameState& after)
{
    return Turn{ player, command, diceThrown(events), stateHash(after) };
}

// --------------------------------------------------------------- replay ---

DiceQueue::DiceQueue()
    : m_dice(std::make_shared<std::deque<int>>())
{
}

void DiceQueue::push(const std::vector<int>& dice)
{
    m_dice->insert(m_dice->end(), dice.begin(), dice.end());
}

void DiceQueue::clear()
{
    m_dice->clear();
}

std::size_t DiceQueue::size() const
{
    return m_dice->size();
}

DieSource DiceQueue::source() const
{
    return [dice = m_dice]() {
        if (dice->empty()) {
            throw std::logic_error("cbcg::protocol: the game needs a die the host did not send");
        }
        const int value = dice->front();
        dice->pop_front();
        return value;
    };
}

std::optional<std::vector<Event>> replay(Game& game, DiceQueue& queue, const Turn& turn)
{
    if (turn.player != game.state().activePlayer) {
        return std::nullopt;
    }

    queue.clear();
    queue.push(turn.dice);

    std::vector<Event> events;
    try {
        events = game.apply(turn.command);
    } catch (const std::logic_error&) {
        return std::nullopt;
    }

    const bool rejected = events.size() == 1 && std::holds_alternative<CommandRejected>(events.front());
    const bool diceLeft = queue.size() != 0;
    queue.clear();
    if (rejected || diceLeft || stateHash(game.state()) != turn.hash) {
        return std::nullopt;
    }
    return events;
}

} // namespace cbcg::protocol
