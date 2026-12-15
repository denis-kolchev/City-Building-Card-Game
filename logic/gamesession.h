#ifndef GAMESESSION_H
#define GAMESESSION_H

// One game for the table window: sends the players' commands to the rules in
// core/ and keeps what the table shows: names, the event log, the card in
// flight. Computer players move by themselves, a step at a time, so people
// can follow them.
//
// A game over the network has a host and clients (see role()). The host keeps
// the game: the commands of people at other computers come in through
// playRemote(), and every command it accepts goes out as turnPlayed(). A
// client only replays the host's turns (playTurn()); the commands of its own
// player go out as commandRequested(). The bots play at the host.
//
// The same model as GameModel.swift of the Mac app, so both apps behave alike.

#include "../carddataconfigreader.h"

#include <cbcg/bot.h>
#include <cbcg/game.h>
#include <cbcg/protocol.h>

#include <QObject>
#include <QSet>
#include <QString>
#include <QThreadPool>
#include <QVector>

#include <memory>
#include <optional>

class QTimer;

class GameSession : public QObject
{
    Q_OBJECT

public:
    /// A computer player's level; the bots live in the core (cbcg::Bot).
    using BotLevel = cbcg::BotLevel;

    /// Who sits at the table before the game starts.
    struct Seat {
        QString name;
        /// Empty for a person.
        std::optional<BotLevel> bot;
        /// A person at another computer.
        bool remote = false;
    };

    struct Player {
        int id = 0;
        QString name;
        std::optional<BotLevel> bot;
        bool remote = false;

        bool isBot() const { return bot.has_value(); }
        /// A person at another computer.
        bool isRemote() const { return remote && !bot; }
        /// A person at this computer.
        bool isLocal() const { return !bot && !remote; }
        Seat seat() const { return { name, bot, remote }; }
    };

    /// Where the game is kept.
    enum class Role {
        Offline, // here, with everyone at this computer
        Host,    // here; people at other computers send their commands
        Client,  // at the host; this computer replays the host's turns
    };

    struct LogEntry {
        enum class Style { Turn, Dice, Income, Payment, Build, Swap, Win, Warning };

        int id = 0;
        Style style = Style::Turn;
        QString text;
    };

    /// A card just bought: the table shows it flying from the market to the
    /// buyer's table and holds the new copy back until it lands.
    struct Flight {
        int id = -1;
        int player = -1;
        CardId card = CardId::None;
    };

    struct SwapChoice {
        int opponent = -1;
        CardId give = CardId::None;
        CardId take = CardId::None;

        bool operator==(const SwapChoice&) const = default;
    };

    static constexpr int kMinPlayers = cbcg::kMinPlayers;
    /// The core allows 5; the table is laid out for up to 4, as on the Mac.
    static constexpr int kMaxPlayers = 4;

    explicit GameSession(QObject *parent = nullptr);
    ~GameSession() override;

    static QString botName(BotLevel level);
    static QString defaultName(int index);
    /// "1 coin", "3 coins".
    static QString coinsText(int amount);

    // ------------------------------------------------------------ cards ---

    /// Texts and pictures of the cards.
    void setCardCatalog(CardCatalog catalog);
    std::shared_ptr<Card> card(CardId id) const;
    QString cardName(CardId id) const;

    // ------------------------------------------------------------ setup ---

    /// A new game with random dice.
    void start(const QVector<Seat>& seats);
    void start(const QVector<Seat>& seats, quint64 seed);
    /// Continues from any state with the given dice; for tests.
    void start(cbcg::GameState state, const QVector<Seat>& seats, cbcg::DieSource dice);
    /// The host's game: as start(), and every accepted command comes out as turnPlayed().
    void host(const QVector<Seat>& seats);
    void host(const QVector<Seat>& seats, quint64 seed);
    /// A game the host keeps, from the host's state; this computer's player
    /// is the one seat that is neither remote nor a bot.
    void join(cbcg::GameState state, const QVector<Seat>& seats);
    /// A new game with the same seats; a client waits for the host instead.
    void restart();
    /// Back to the setup screen.
    void leave();

    Role role() const { return m_role; }
    bool isNetworkGame() const { return m_role != Role::Offline; }

    // ------------------------------------------------------------ state ---

    bool isPlaying() const { return m_game != nullptr; }
    /// Only while playing.
    const cbcg::GameState& state() const;

    const QVector<Player>& players() const { return m_players; }
    int activePlayer() const;
    const Player* active() const;
    cbcg::Phase phase() const;

    int coins(int player) const;
    int count(int player, CardId card) const;
    int landmarksBuilt(int player) const;
    /// Copies left in the market.
    int supply(CardId card) const;

    /// The last roll: one or two dice; empty before the first roll.
    QVector<int> dice() const;
    int diceTotal() const;
    /// Grows with every roll, so the dice can tumble even on the same result.
    int rollCount() const { return m_rollCount; }
    std::optional<int> winner() const;

    const QVector<LogEntry>& log() const { return m_log; }
    /// Why the rules refused the last command.
    QString notice() const { return m_notice; }

    bool canRollTwo() const;
    /// The active player could build the card now, person or bot.
    bool isBuyable(CardId card) const { return m_buyable.contains(card); }
    bool anyBuyable() const { return !m_buyable.isEmpty(); }
    /// A person may build the card now.
    bool canBuy(CardId card) const { return isHumanTurn() && isBuyable(card); }
    const QVector<SwapChoice>& swapChoices() const { return m_swapChoices; }

    /// A person at this computer may act now: not a bot, not a person elsewhere.
    bool isHumanTurn() const;
    /// A bot is choosing its move.
    bool isBotThinking() const { return m_botThinking; }
    /// The pause before each bot move, so people can see what happens.
    void setBotDelay(int milliseconds) { m_botDelay = milliseconds; }

    /// The last roll activates the card on the player's table.
    bool isActivated(CardId card, int player) const;

    // ----------------------------------------------------------- flight ---

    std::optional<Flight> flight() const { return m_flight; }
    /// Copies of the card the table shows: the one in flight is not there yet.
    int shownCount(CardId card, int player) const;
    /// The flying card reached the table.
    void land(int flightId);

    // --------------------------------------------------------- commands ---

    void rollDice(int count);
    void keepRoll();
    /// Radio Tower: throws the same number of dice again.
    void reroll();
    void buy(CardId card);
    void pass();
    void swap(const SwapChoice& choice);
    void declineSwap();

    // ---------------------------------------------------------- network ---

    /// Host: a command of the person at another computer in the seat.
    /// Returns why it is refused; a refused command changes nothing here.
    std::optional<cbcg::RejectReason> playRemote(int player, const cbcg::Command& command);
    /// Client: a turn of the host. False when it does not fit this game:
    /// desynced() asks for the host's state.
    bool playTurn(const cbcg::protocol::Turn& turn);
    /// Client: the host's state, after a lost connection or a lost track.
    void resync(cbcg::GameState state, const QVector<Seat>& seats);
    /// Client: the host refused a command of this computer's player.
    void showRejection(cbcg::RejectReason reason);
    /// Who plays for the seat from now on: a bot for a person who lost the
    /// connection, and the person again on return.
    void setSeat(int player, const Seat& seat);
    /// A line about the connection in the log.
    void note(const QString& text);

signals:
    /// Anything the table shows changed.
    void changed();
    void gameStarted();
    void gameLeft();
    void logAppended(const GameSession::LogEntry& entry);
    /// A roll happened: the dice tumble.
    void diceRolled();
    void flightStarted(int flightId, int player, CardId card);
    /// The card landed on the table: it bounces.
    void cardLanded(int player, CardId card);

    /// Host: a command was accepted; every client must replay it.
    void turnPlayed(const cbcg::protocol::Turn& turn);
    /// Client: this computer's player chose a command for the host.
    void commandRequested(const cbcg::Command& command);
    /// Client: a turn of the host did not fit this game.
    void desynced();

private:
    void begin(Role role, cbcg::GameState state, const QVector<Seat>& seats, cbcg::DieSource dice);
    void setPlayers(const QVector<Seat>& seats, int count);
    /// What a person asked for: played here, or sent to the host.
    void run(const cbcg::Command& command);
    /// Applies the command here; the host also sends it out.
    void play(const cbcg::Command& command);
    /// The log line some commands bring, before they are played.
    void describe(const cbcg::Command& command);
    /// Shows what the events changed.
    void show(const std::vector<cbcg::Event>& events);
    void handle(const cbcg::Event& event);
    void refresh();
    void append(LogEntry::Style style, const QString& text);
    QString playerName(int player) const;
    static QString rejectText(cbcg::RejectReason reason);

    /// Radio Tower: back to the roll, where a bot picks the dice again.
    void rerollOnly();

    void scheduleBotMove();
    void stopBots();
    void startBotThinking();
    void playBotMove(const cbcg::Command& command);

    CardCatalog m_catalog;
    Role m_role = Role::Offline;
    std::unique_ptr<cbcg::Game> m_game;
    /// Client: the dice of the host's turns.
    cbcg::protocol::DiceQueue m_hostDice;
    QVector<Player> m_players;
    QVector<LogEntry> m_log;
    QString m_notice;
    int m_rollCount = 0;
    int m_nextLogId = 0;
    int m_nextFlightId = 0;
    std::optional<Flight> m_flight;

    QSet<CardId> m_buyable;
    QVector<SwapChoice> m_swapChoices;
    bool m_canRollTwo = false;

    QTimer *m_botTimer = nullptr;
    QThreadPool m_botThreads;
    bool m_botThinking = false;
    int m_botDelay = 800;
    /// Grows with every bot request and every new game, so an old answer is ignored.
    int m_botRequest = 0;
};

#endif // GAMESESSION_H
