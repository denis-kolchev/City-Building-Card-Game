#include "netmessages.h"

#include <QUrl>

namespace netmsg {

int version()
{
    // A change of either format keeps players of different versions apart.
    return kVersion * 1000 + cbcg::protocol::kVersion;
}

Words words(const QByteArray& line)
{
    return line.split(' ');
}

QByteArray rest(const Words& words, qsizetype at)
{
    QByteArray line;
    for (qsizetype index = at; index < words.size(); ++index) {
        if (index > at) {
            line += ' ';
        }
        line += words[index];
    }
    return line;
}

QByteArray encodeName(const QString& name)
{
    if (name.isEmpty()) {
        return "-";
    }
    // Everything but letters, digits and "._" is encoded, so "-" alone never is a name.
    return QUrl::toPercentEncoding(name, QByteArray(), "-~");
}

QString decodeName(const QByteArray& word)
{
    if (word == "-") {
        return {};
    }
    return QString::fromUtf8(QByteArray::fromPercentEncoding(word)).left(40);
}

QByteArray botWord(cbcg::BotLevel level)
{
    return "b" + QByteArray::number(int(level));
}

std::optional<cbcg::BotLevel> decodeBot(const QByteArray& word)
{
    if (word.size() != 2 || word[0] != 'b') {
        return std::nullopt;
    }
    const int level = word[1] - '0';
    if (level < 0 || level >= cbcg::kBotLevelCount) {
        return std::nullopt;
    }
    return cbcg::BotLevel(level);
}

std::optional<int> decodeNumber(const QByteArray& word, int min, int max)
{
    bool ok = false;
    const int value = word.toInt(&ok);
    if (!ok || value < min || value > max || word.startsWith('+')) {
        return std::nullopt;
    }
    return value;
}

QByteArray encodeSeats(const QVector<GameSession::Seat>& seats)
{
    QByteArray line = QByteArray::number(seats.size());
    for (const GameSession::Seat& seat : seats) {
        line += ' ';
        line += seat.bot ? botWord(*seat.bot) : QByteArray("p");
        line += ' ';
        line += encodeName(seat.name);
    }
    return line;
}

std::optional<QVector<GameSession::Seat>> decodeSeats(const Words& words, qsizetype& at)
{
    if (at >= words.size()) {
        return std::nullopt;
    }
    const auto count = decodeNumber(words[at], cbcg::kMinPlayers, cbcg::kMaxPlayers);
    if (!count || at + 1 + 2 * *count > words.size()) {
        return std::nullopt;
    }
    ++at;
    QVector<GameSession::Seat> seats;
    for (int index = 0; index < *count; ++index) {
        GameSession::Seat seat;
        const QByteArray& kind = words[at++];
        if (kind == "p") {
            seat.remote = true;
        } else if (auto level = decodeBot(kind)) {
            seat.bot = level;
        } else {
            return std::nullopt;
        }
        seat.name = decodeName(words[at++]);
        seats.push_back(seat);
    }
    return seats;
}

QVector<GameSession::Seat> markOwnSeat(QVector<GameSession::Seat> seats, int seat)
{
    for (int index = 0; index < seats.size(); ++index) {
        if (!seats[index].bot) {
            seats[index].remote = index != seat;
        }
    }
    return seats;
}

QByteArray encodeLobby(const QVector<LobbySeat>& seats)
{
    QByteArray line = QByteArray::number(seats.size());
    for (const LobbySeat& seat : seats) {
        line += ' ';
        line += seat.bot ? botWord(*seat.bot) : seat.open ? QByteArray("o") : QByteArray("p");
        line += ' ';
        line += encodeName(seat.name);
    }
    return line;
}

std::optional<QVector<LobbySeat>> decodeLobby(const Words& words, qsizetype& at)
{
    if (at >= words.size()) {
        return std::nullopt;
    }
    const auto count = decodeNumber(words[at], cbcg::kMinPlayers, cbcg::kMaxPlayers);
    if (!count || at + 1 + 2 * *count > words.size()) {
        return std::nullopt;
    }
    ++at;
    QVector<LobbySeat> seats;
    for (int index = 0; index < *count; ++index) {
        LobbySeat seat;
        const QByteArray& kind = words[at++];
        if (kind == "o") {
            seat.open = true;
        } else if (auto level = decodeBot(kind)) {
            seat.bot = level;
        } else if (kind != "p") {
            return std::nullopt;
        }
        seat.name = decodeName(words[at++]);
        seats.push_back(seat);
    }
    return seats;
}

} // namespace netmsg
