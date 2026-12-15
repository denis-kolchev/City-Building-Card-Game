#pragma once

// The lines the host and the clients send each other. Each line is a word
// for its kind, then its words separated by single spaces:
//
//   client -> host
//     hello <version> <token or -> <name>      the first line; the token comes back after a lost connection
//     cmd <command>                            a command of the client's player (cbcg::protocol)
//     sync                                     the client lost track: send the state
//     bye                                      the client leaves
//
//   host -> client
//     welcome <seat> <token>                   the client sits at the seat
//     refused <version|full|started>           no seat for the client
//     lobby <seats>                            who sits where before the game
//     start <seat> <seats> <state>             a new game
//     state <seat> <seats> <state>             the game so far, after a lost connection or track
//     turn <turn>                              a command the host accepted (cbcg::protocol)
//     rejected <reason>                        the client's command was refused (cbcg::RejectReason)
//     away <seat>                              the player lost the connection
//     bot <seat> <level>                       a bot plays for the player who is away
//     back <seat>                              the player is back
//     bye                                      the host closed the table
//
// Both sides also send "ping" now and then; the connection drops it.
//
// <seats> is the count, then a kind and a name for each seat. The kinds:
// p a person, o an open seat (lobby only), b0 b1 b2 a bot of that level.
// A name is one word, percent-encoded; "-" is an empty name.

#include "logic/gamesession.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QVector>

#include <optional>

namespace netmsg {

/// The port a host listens on unless told otherwise.
inline constexpr quint16 kDefaultPort = 47820;

/// The text format of these lines; with cbcg::protocol::kVersion it is the
/// version a client says hello with.
inline constexpr int kVersion = 1;

int version();

/// A seat before the game: who sits there or that it waits for a person.
struct LobbySeat {
    QString name;
    std::optional<cbcg::BotLevel> bot;
    bool open = false;

    bool operator==(const LobbySeat&) const = default;
};

using Words = QList<QByteArray>;

/// The words of a line.
Words words(const QByteArray& line);
/// The words from `at` on, as one line again.
QByteArray rest(const Words& words, qsizetype at);

QByteArray encodeName(const QString& name);
QString decodeName(const QByteArray& word);

QByteArray encodeSeats(const QVector<GameSession::Seat>& seats);
/// Reads <seats> from `at` and moves `at` past them. A client's view: every
/// person is remote, see markOwnSeat().
std::optional<QVector<GameSession::Seat>> decodeSeats(const Words& words, qsizetype& at);
/// Every person but the one at `seat` is at another computer.
QVector<GameSession::Seat> markOwnSeat(QVector<GameSession::Seat> seats, int seat);

QByteArray encodeLobby(const QVector<LobbySeat>& seats);
std::optional<QVector<LobbySeat>> decodeLobby(const Words& words, qsizetype& at);

/// "b0", "b1", "b2".
QByteArray botWord(cbcg::BotLevel level);
std::optional<cbcg::BotLevel> decodeBot(const QByteArray& word);

/// A whole number in [min, max], or nothing.
std::optional<int> decodeNumber(const QByteArray& word, int min, int max);

} // namespace netmsg
