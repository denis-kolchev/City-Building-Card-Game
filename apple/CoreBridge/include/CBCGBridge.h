#pragma once

// A narrow facade over cbcg::Game for Swift.
//
// Swift does not handle std::variant and std::function well, so nothing from
// core/include crosses this border: commands are plain methods, events are one
// flat struct with a kind and fields, and cards are plain ints (CardId values).
// Names and descriptions of cards live in the app's String Catalog, under keys
// built from cardKey().
//
// A network game sends the texts of cbcg::protocol (see core/include/cbcg/
// protocol.h): the host plays commands and sends each one out as a turn, the
// others replay the turns with the host's dice. These texts cross as
// std::string.

#include <cstdint>
#include <memory>
#include <string>

namespace cbcg::bridge {

enum class Phase : std::uint8_t {
    Roll,
    RerollDecision,
    BusinessSwap,
    Build,
    GameOver,
};

enum class CardColor : std::uint8_t {
    Landmark,
    Red,
    Green,
    Blue,
    Purple,
};

enum class CardType : std::uint8_t {
    Agricultural,
    Farm,
    Shop,
    Dining,
    Mining,
    Production,
    Fruit,
    Major,
    Landmark,
};

enum class RejectReason : std::uint8_t {
    WrongPhase,
    GameOver,
    InvalidDiceCount,
    NeedsRailwayStation,
    UnknownCard,
    SoldOut,
    AlreadyOwned,
    NotEnoughCoins,
    InvalidSwap,
};

enum class EventKind : std::uint8_t {
    DiceRolled,     // player, die1, die2 (0 after a one-die roll)
    RerollOffered,  // player
    CoinsEarned,    // player, amount, card (the source)
    CoinsPaid,      // player pays otherPlayer: amount, card (the source)
    SwapOffered,    // player
    CardsSwapped,   // player gives card to otherPlayer and takes otherCard
    CardBought,     // player, card, amount (the price)
    BuildStarted,   // player
    TurnStarted,    // player, extraTurn
    GameWon,        // player
    Rejected,       // reason
};

/// One event of cbcg::Event, flattened. Fields an event does not use keep
/// their defaults.
struct Event {
    EventKind kind = EventKind::Rejected;
    int player = -1;
    int otherPlayer = -1;
    int amount = 0;
    int die1 = 0;
    int die2 = 0;
    int card = -1;
    int otherCard = -1;
    bool extraTurn = false;
    RejectReason reason = RejectReason::WrongPhase;
};

/// The computer players' levels, as cbcg::BotLevel.
enum class BotLevel : std::uint8_t {
    Easy,
    Normal,
    Hard,
};

enum class CommandKind : std::uint8_t {
    RollDice,    // dice
    KeepRoll,
    Reroll,
    Buy,         // card
    Pass,
    SwapCards,   // opponent, give, take
    DeclineSwap,
};

/// One cbcg::Command, flattened: what a person or a bot does.
struct BotMove {
    CommandKind kind = CommandKind::Pass;
    int dice = 0;
    int card = -1;
    int opponent = -1;
    int give = -1;
    int take = -1;
};

// ------------------------------------------------------------- the cards ---

int cardCount();
int minPlayers();
int maxPlayers();

/// A stable ASCII name of the card, such as "WheatField"; "" for a bad id.
const char* cardKey(int card);
CardColor cardColor(int card);
CardType cardType(int card);
int cardPrice(int card);
/// The dice that activate the card; 0 and 0 for landmarks.
int cardRollMin(int card);
int cardRollMax(int card);
bool isLandmark(int card);
/// Business Center can swap the card: an establishment, not a purple one.
bool isSwappable(int card);

// ----------------------------------------------------------- the texts ---

/// cbcg::protocol::kVersion: players of other versions do not play together.
int protocolVersion();

/// "roll 2", "buy 6", "swap 1 4 12"...
std::string encodeMove(const BotMove& move);
/// The command of a text; `ok` tells whether the text was one.
BotMove decodeMove(const std::string& text, bool& ok);
/// The command of a turn's text, and the player who sent it.
BotMove decodeTurnMove(const std::string& turn, int& player, bool& ok);

// --------------------------------------------------------------- a game ---

/// A frozen copy of a game's state. A bot may think about it on any thread:
/// the game it came from goes on independently.
class Snapshot {
public:
    /// The move a bot of `level` makes for the active player. A Hard bot can
    /// take a second or so; call this off the main thread.
    BotMove botMove(BotLevel level, std::uint64_t seed) const;

private:
    friend class Session;
    struct Impl;
    std::shared_ptr<const Impl> m_impl;
};

/// One game. Copies share the same game, like references.
class Session {
public:
    /// A new game for 2 to 5 players; other counts are clamped.
    Session(int playerCount, std::uint64_t seed);

    // Commands. Each one returns the number of events it caused; read them
    // with event(). A command that breaks the rules gives one Rejected event.
    int rollDice(int count);
    int keepRoll();
    int reroll();
    int buy(int card);
    int pass();
    int swap(int opponent, int give, int take);
    int declineSwap();
    int play(const BotMove& move);

    /// The events of the last command, 0 <= index < eventCount().
    int eventCount() const;
    Event event(int index) const;

    // The state.
    int playerCount() const;
    int activePlayer() const;
    Phase phase() const;
    int coins(int player) const;
    int cards(int player, int card) const;
    /// Copies left in the market; 0 for landmarks.
    int supply(int card) const;
    int die1() const;
    int die2() const;
    bool rerollUsed() const;
    /// The winner, or -1.
    int winner() const;

    // What the active player may do now.
    bool canRollTwo() const;
    bool canBuy(int card) const;
    bool canSwap(int opponent, int give, int take) const;

    /// The state as it is now, for a bot.
    Snapshot snapshot() const;
    /// A game of its own from here on, to try a command on.
    Session clone() const;

    // The network game.

    /// The whole state as text, for the players who join.
    std::string state() const;
    /// cbcg::protocol::stateHash(): equal on every computer that keeps up.
    std::uint64_t stateHash() const;
    /// The turn of the last command for the others; "" when it was rejected.
    std::string lastTurn() const;
    /// From now on this game is the host's copy: its state comes from the
    /// text, and its dice from the turns of replay(). False for a bad text,
    /// which leaves the game as it was.
    bool followHost(const std::string& state);
    /// Replays one turn of the host. The events, or -1 when the turn does not
    /// fit this game any more: then it needs the host's state again.
    int replay(const std::string& turn);

private:
    struct Impl;
    std::shared_ptr<Impl> m_impl;
};

} // namespace cbcg::bridge
