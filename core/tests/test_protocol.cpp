// The texts players send each other, and games replayed from them.

#include "helpers.h"

#include <cbcg/protocol.h>

#include <random>
#include <string>

using namespace cbcg;
using namespace cbcg::protocol;
using namespace cbcg::test;

namespace {

/// Random legal commands from the seed, applied until the game ends.
struct RandomGame {
    Game game;
    std::mt19937_64 choices;

    RandomGame(int playerCount, std::uint64_t seed)
        : game(playerCount, seed)
        , choices(seed * 104729 + 3)
    {
    }

    bool over() const { return game.state().phase == Phase::GameOver; }

    Command next()
    {
        const auto legal = game.legalCommands();
        REQUIRE_FALSE(legal.empty());
        return legal[choices() % legal.size()];
    }
};

std::vector<Command> everyCommand()
{
    std::vector<Command> commands{ RollDice{ 1 }, RollDice{ 2 }, KeepRoll{}, Reroll{}, Pass{}, DeclineSwap{} };
    for (const CardInfo& info : kCards) {
        commands.push_back(Buy{ info.id });
    }
    commands.push_back(SwapCards{ 0, CardId::WheatField, CardId::FruitMarket });
    commands.push_back(SwapCards{ kMaxPlayers - 1, CardId::BusinessCenter, CardId::Bakery });
    return commands;
}

} // namespace

// ------------------------------------------------------------- commands ---

TEST_CASE("Commands read as words", "[protocol]")
{
    CHECK(encode(Command{ RollDice{ 2 } }) == "roll 2");
    CHECK(encode(Command{ KeepRoll{} }) == "keep");
    CHECK(encode(Command{ Reroll{} }) == "reroll");
    CHECK(encode(Command{ Buy{ CardId::Bakery } }) == "buy 6");
    CHECK(encode(Command{ Pass{} }) == "pass");
    CHECK(encode(Command{ SwapCards{ 1, CardId::WheatField, CardId::BusinessCenter } }) == "swap 1 4 12");
    CHECK(encode(Command{ DeclineSwap{} }) == "decline");
}

TEST_CASE("Every command decodes to itself", "[protocol]")
{
    for (const Command& command : everyCommand()) {
        const std::string text = encode(command);
        CAPTURE(text);
        const auto decoded = decodeCommand(text);
        REQUIRE(decoded);
        CHECK(*decoded == command);
    }
}

TEST_CASE("Commands that the encoder never writes are refused", "[protocol]")
{
    const char* const bad[] = {
        "", " ", "jump", "Roll 1", "roll", "roll 0", "roll 3", "roll 1 1", "roll x", "roll +1",
        "roll  1", " pass", "pass ", "pass now", "buy", "buy 19", "buy -1", "buy 6.0",
        "swap 0 4", "swap 5 4 6", "swap 0 4 19", "keep\n", "decline 1",
    };
    for (const char* text : bad) {
        CAPTURE(text);
        CHECK_FALSE(decodeCommand(text));
    }
}

TEST_CASE("Only a roll throws dice", "[protocol]")
{
    CHECK(diceThrownBy(RollDice{ 1 }) == 1);
    CHECK(diceThrownBy(RollDice{ 2 }) == 2);
    CHECK(diceThrownBy(RollDice{ 3 }) == 0);
    CHECK(diceThrownBy(Reroll{}) == 0);
    CHECK(diceThrownBy(Buy{ CardId::Cafe }) == 0);
}

// ---------------------------------------------------------------- state ---

TEST_CASE("States decode to themselves at every step of a game", "[protocol]")
{
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        CAPTURE(seed);
        RandomGame random(2 + int(seed % 4), seed);
        for (int step = 0; step < 3000; ++step) {
            const GameState& state = random.game.state();
            const std::string text = encode(state);
            const auto decoded = decodeState(text);
            REQUIRE(decoded);
            REQUIRE(encode(*decoded) == text);
            REQUIRE(stateHash(*decoded) == stateHash(state));
            if (random.over()) {
                REQUIRE(decoded->winner == state.winner);
                break;
            }
            random.game.apply(random.next());
        }
    }
}

TEST_CASE("A state's text lists the table in a fixed order", "[protocol]")
{
    GameState state = Game::initialState(2);
    state.activePlayer = 1;
    state.phase = Phase::Build;
    state.dice = { 3, 4 };
    state.rerollUsed = true;
    state.players[1].coins = 12;
    give(state, 1, CardId::RailwayStation);

    // players active phase dice dice reroll winner | supply x19 | coins cards x19 (each player)
    CHECK(encode(state) ==
          "2 1 3 3 4 1 -1 "
          "0 0 0 0 6 6 6 6 6 6 2 2 2 6 6 6 6 6 6 "
          "3 0 0 0 0 1 0 1 0 0 0 0 0 0 0 0 0 0 0 0 "
          "12 1 0 0 0 1 0 1 0 0 0 0 0 0 0 0 0 0 0 0");
}

TEST_CASE("Broken state texts are refused", "[protocol]")
{
    const std::string good = encode(Game::initialState(3));
    REQUIRE(decodeState(good));

    CHECK_FALSE(decodeState(""));
    CHECK_FALSE(decodeState(good.substr(0, good.size() - 2)));   // a number short
    CHECK_FALSE(decodeState(good + " 0"));                         // a number too many
    CHECK_FALSE(decodeState(good + " "));
    CHECK_FALSE(decodeState("6" + good.substr(1)));                // six players
    CHECK_FALSE(decodeState("3 3" + good.substr(3)));              // active player out of range
    CHECK_FALSE(decodeState("3 0 5" + good.substr(5)));            // no such phase
    CHECK_FALSE(decodeState("3 0 0 7" + good.substr(7)));          // a die of 7
    CHECK_FALSE(decodeState("3 0 0 0 0 0 3" + good.substr(14)));   // winner out of range

    GameState twoStations = Game::initialState(2);
    twoStations.players[0].cards[index(CardId::RailwayStation)] = 2;
    CHECK_FALSE(decodeState(encode(twoStations)));

    GameState debt = Game::initialState(2);
    debt.players[1].coins = -1;
    CHECK_FALSE(decodeState(encode(debt)));
}

TEST_CASE("The hash of a state is the same everywhere and tells states apart", "[protocol]")
{
    // A fixed value: every platform and every compiler must agree on it.
    CHECK(stateHash(Game::initialState(2)) == 0x85a720ed7f190fffull);

    GameState state = Game::initialState(4);
    const auto before = stateHash(state);
    state.players[2].coins += 1;
    CHECK(stateHash(state) != before);
    state.players[2].coins -= 1;
    CHECK(stateHash(state) == before);
    state.winner = 0;
    CHECK(stateHash(state) != before);
}

// ----------------------------------------------------------------- turn ---

TEST_CASE("Turns decode to themselves", "[protocol]")
{
    const Turn roll{ 2, RollDice{ 2 }, { 6, 1 }, 0x0123456789abcdefull };
    CHECK(encode(roll) == "2 0123456789abcdef 2 6 1 roll 2");
    REQUIRE(decodeTurn(encode(roll)));
    CHECK(*decodeTurn(encode(roll)) == roll);

    const Turn buy{ 0, Buy{ CardId::Mine }, {}, 0 };
    CHECK(encode(buy) == "0 0000000000000000 0 buy 15");
    REQUIRE(decodeTurn(encode(buy)));
    CHECK(*decodeTurn(encode(buy)) == buy);

    const Turn swap{ 4, SwapCards{ 3, CardId::Cafe, CardId::Stadium }, {}, ~0ull };
    REQUIRE(decodeTurn(encode(swap)));
    CHECK(*decodeTurn(encode(swap)) == swap);
}

TEST_CASE("Turns whose dice do not fit the command are refused", "[protocol]")
{
    CHECK(decodeTurn("0 0000000000000000 1 3 roll 1"));
    CHECK_FALSE(decodeTurn("0 0000000000000000 0 roll 1"));       // no die
    CHECK_FALSE(decodeTurn("0 0000000000000000 1 3 roll 2"));     // one die short
    CHECK_FALSE(decodeTurn("0 0000000000000000 1 3 pass"));       // a die without a roll
    CHECK_FALSE(decodeTurn("0 0000000000000000 1 7 roll 1"));     // a die of 7
    CHECK_FALSE(decodeTurn("0 0000000000000000 1 0 roll 1"));
    CHECK_FALSE(decodeTurn("0 0000000000000000 3 1 2 3 roll 2")); // three dice
    CHECK_FALSE(decodeTurn("5 0000000000000000 0 pass"));         // no sixth player
    CHECK_FALSE(decodeTurn("0 000000000000000 0 pass"));          // 15 hex digits
    CHECK_FALSE(decodeTurn("0 00000000000000000 0 pass"));        // 17
    CHECK_FALSE(decodeTurn("0 000000000000000g 0 pass"));
    CHECK_FALSE(decodeTurn("0 0000000000000000 0 pass 1"));
    CHECK_FALSE(decodeTurn("0 0000000000000000 0"));
}

TEST_CASE("The dice of a turn come from the DiceRolled events", "[protocol]")
{
    const std::vector<Event> events{
        DiceRolled{ 0, 4, 0 },
        CoinsEarned{ 0, 1, CardId::Bakery },
        DiceRolled{ 0, 2, 5 },
    };
    CHECK(diceThrown(events) == std::vector<int>{ 4, 2, 5 });
    CHECK(diceThrown({}).empty());
}

// --------------------------------------------------------------- replay ---

TEST_CASE("Players replaying the host's turns keep the host's game", "[protocol]")
{
    for (std::uint64_t seed = 1; seed <= 40; ++seed) {
        const int playerCount = 2 + int(seed % 4);
        CAPTURE(seed, playerCount);

        RandomGame host(playerCount, seed);
        const auto start = decodeState(encode(host.game.state()));
        REQUIRE(start);
        DiceQueue queue;
        Game player(*start, queue.source());

        int turns = 0;
        for (; turns < 5000 && !host.over(); ++turns) {
            const int active = host.game.state().activePlayer;
            const Command command = host.next();
            const auto hostEvents = host.game.apply(command);
            REQUIRE_FALSE(isRejected(hostEvents));

            const auto turn = decodeTurn(encode(makeTurn(active, command, hostEvents, host.game.state())));
            REQUIRE(turn);
            const auto events = replay(player, queue, *turn);
            REQUIRE(events.has_value());
            const bool sameEvents = *events == hostEvents;
            REQUIRE(sameEvents);
        }
        CHECK(host.over());
        CHECK(encode(player.state()) == encode(host.game.state()));
        CHECK(player.state().winner == host.game.state().winner);
    }
}

TEST_CASE("A player notices a turn that does not fit the game", "[protocol]")
{
    Game host(3, 7);
    DiceQueue queue;
    const auto apply = [&](Game& player, const Turn& turn) { return replay(player, queue, turn); };

    const auto events = host.apply(RollDice{ 1 });
    const Turn good = makeTurn(0, RollDice{ 1 }, events, host.state());

    SECTION("the right turn")
    {
        Game player(Game::initialState(3), queue.source());
        CHECK(apply(player, good).has_value());
        CHECK(stateHash(player.state()) == stateHash(host.state()));
    }

    SECTION("another player's turn changes nothing")
    {
        Game player(Game::initialState(3), queue.source());
        Turn wrong = good;
        wrong.player = 1;
        CHECK_FALSE(apply(player, wrong).has_value());
        CHECK(encode(player.state()) == encode(Game::initialState(3)));
    }

    SECTION("other dice give another hash")
    {
        Game player(Game::initialState(3), queue.source());
        Turn wrong = good;
        wrong.dice = { good.dice[0] % 6 + 1 };
        CHECK_FALSE(apply(player, wrong).has_value());
    }

    SECTION("a die too many")
    {
        Game player(Game::initialState(3), queue.source());
        Turn wrong = good;
        wrong.dice.push_back(3);
        CHECK_FALSE(apply(player, wrong).has_value());
    }

    SECTION("a die too few")
    {
        Game player(Game::initialState(3), queue.source());
        Turn wrong = good;
        wrong.dice.clear();
        CHECK_FALSE(apply(player, wrong).has_value());
    }

    SECTION("a command the player's game rejects")
    {
        Game player(Game::initialState(3), queue.source());
        CHECK_FALSE(apply(player, Turn{ 0, RollDice{ 2 }, { 1, 2 }, good.hash }).has_value()); // no Railway Station
        CHECK(queue.size() == 0);
    }

    SECTION("a player whose state went wrong")
    {
        GameState drifted = Game::initialState(3);
        drifted.players[2].coins = 4;
        Game player(drifted, queue.source());
        CHECK_FALSE(apply(player, good).has_value());
    }
}
