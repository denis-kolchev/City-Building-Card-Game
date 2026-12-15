// Bot tournaments: plays many games between bots and prints who wins.
//
//     bot_arena hard normal                 2 players, 100 games
//     bot_arena hard normal normal -g 300   3 players, 300 games
//     bot_arena "custom:tol=0,rollouts=20" normal
//
// Seats rotate from game to game, so going first helps no one in particular.
// A custom bot starts from Normal; lm (roundsPerLandmark), tol, rollouts and
// candidates change its settings (see BotSettings). Games run on all cores.

#include <cbcg/bot.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace cbcg;

namespace {

struct Entrant {
    std::string name;
    BotSettings settings;
};

bool parseEntrant(const std::string& text, Entrant& out)
{
    out.name = text;
    if (text == "easy") {
        out.settings = botSettings(BotLevel::Easy);
        return true;
    }
    if (text == "normal") {
        out.settings = botSettings(BotLevel::Normal);
        return true;
    }
    if (text == "hard") {
        out.settings = botSettings(BotLevel::Hard);
        return true;
    }
    const std::string prefix = "custom:";
    if (text.rfind(prefix, 0) != 0) {
        return false;
    }
    out.settings = botSettings(BotLevel::Normal);
    std::size_t start = prefix.size();
    while (start < text.size()) {
        const std::size_t end = std::min(text.find(',', start), text.size());
        const std::string item = text.substr(start, end - start);
        const std::size_t eq = item.find('=');
        if (eq == std::string::npos) {
            return false;
        }
        const std::string key = item.substr(0, eq);
        const double value = std::atof(item.substr(eq + 1).c_str());
        if (key == "lm") {
            out.settings.roundsPerLandmark = value;
        } else if (key == "rollouts") {
            out.settings.rollouts = int(value);
        } else if (key == "candidates") {
            out.settings.candidates = int(value);
        } else if (key == "tol") {
            out.settings.tolerance = value;
        } else {
            return false;
        }
        start = end + 1;
    }
    return true;
}

} // namespace

int main(int argc, char** argv)
{
    std::vector<Entrant> entrants;
    int games = 100;
    std::uint64_t seed = 1;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if ((arg == "-g" || arg == "--games") && i + 1 < argc) {
            games = std::atoi(argv[++i]);
        } else if ((arg == "-s" || arg == "--seed") && i + 1 < argc) {
            seed = std::strtoull(argv[++i], nullptr, 10);
        } else {
            Entrant entrant;
            if (!parseEntrant(arg, entrant)) {
                std::fprintf(stderr, "Unknown bot: %s (easy, normal, hard or custom:key=value,...)\n", arg.c_str());
                return 2;
            }
            entrants.push_back(entrant);
        }
    }
    if (entrants.size() < std::size_t(kMinPlayers) || entrants.size() > std::size_t(kMaxPlayers)) {
        std::fprintf(stderr, "Usage: bot_arena BOT BOT [BOT...] [-g GAMES] [-s SEED]\n");
        return 2;
    }

    const int players = int(entrants.size());
    std::vector<int> wins(players, 0);
    int unfinished = 0;
    long long totalTurns = 0;
    bool illegal = false;
    std::mutex results;
    std::atomic<int> nextGame{ 0 };
    const auto started = std::chrono::steady_clock::now();

    const auto playGames = [&]() {
        for (int g = nextGame++; g < games; g = nextGame++) {
            const std::uint64_t gameSeed = seed * 1'000'003 + g;
            Game game(players, gameSeed);
            std::vector<Bot> bots;
            std::vector<int> entrantOfSeat(players);
            for (int seat = 0; seat < players; ++seat) {
                entrantOfSeat[seat] = (seat + g) % players;
                bots.emplace_back(entrants[entrantOfSeat[seat]].settings, gameSeed * 31 + seat);
            }

            int turns = 0;
            bool rejected = false;
            for (int step = 0; step < 20'000 && game.state().phase != Phase::GameOver && !rejected; ++step) {
                const int seat = game.state().activePlayer;
                for (const Event& event : game.apply(bots[seat].choose(game.state()))) {
                    rejected = rejected || std::holds_alternative<CommandRejected>(event);
                    turns += std::holds_alternative<TurnStarted>(event) ? 1 : 0;
                }
            }

            const std::lock_guard lock(results);
            if (rejected) {
                std::fprintf(stderr, "A bot made an illegal move in game %d\n", g);
                illegal = true;
            } else if (game.state().winner) {
                ++wins[entrantOfSeat[*game.state().winner]];
                totalTurns += turns;
            } else {
                ++unfinished;
            }
        }
    };

    std::vector<std::thread> threads;
    const int threadCount = int(std::max(1u, std::thread::hardware_concurrency()));
    for (int t = 0; t < threadCount; ++t) {
        threads.emplace_back(playGames);
    }
    for (std::thread& thread : threads) {
        thread.join();
    }
    if (illegal) {
        return 1;
    }

    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    std::printf("%d games, %d players, %.1f s\n", games, players, seconds);
    for (int i = 0; i < players; ++i) {
        std::printf("  %-40s %5.1f%% wins\n", entrants[i].name.c_str(), 100.0 * wins[i] / games);
    }
    if (games > unfinished) {
        std::printf("  average game: %.1f turns\n", double(totalTurns) / (games - unfinished));
    }
    if (unfinished > 0) {
        std::printf("  unfinished: %d\n", unfinished);
    }
    return 0;
}
