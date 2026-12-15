// GameLogic: the signals the windows get for each action.

#include "testgame.h"

#include <catch2/catch_test_macros.hpp>

using namespace cbcg;

TEST_CASE("Starting a game shows the market, the landmarks and the starting cards", "[adapter]")
{
    TestGame game(3);
    const QStringList log = game.takeLog();

    CHECK(log.count("sendBankGetsCard Cafe") == 6);
    CHECK(log.count("sendBankGetsCard Stadium") == 3);
    CHECK(log.count("sendBankGetsCard Radio Tower") == 1);
    CHECK(log.count("sendPlayerGetsCard 2 Wheat Field") == 1);
    CHECK(log.count("sendPlayerGetsCard 2 Bakery") == 1);
    CHECK(log.count("sendPlayerBalanceChanged 1 3") == 1);
    CHECK_FALSE(log.contains("sendRollTwoDiceAvailable 0"));
}

TEST_CASE("A turn sends each phase signal once", "[adapter]")
{
    TestGame game(2);
    game.takeLog();

    game.roll({ 4 });
    CHECK(game.takeLog() == QStringList{ "sendDiceRollResult 0 4,0", "finishIncomeState 0" });

    game.logic().handleSkipButtonClicked();
    CHECK(game.takeLog() == QStringList{ "finishPurchaseState 0", "finishWaitState 1" });
}

TEST_CASE("Income updates the balances before the build phase", "[adapter]")
{
    TestGame game(2);
    game.takeLog();

    game.roll({ 1 });

    CHECK(game.takeLog() == QStringList{
        "sendDiceRollResult 0 1,0",
        "sendPlayerBalanceChanged 0 4",
        "sendPlayerBalanceChanged 1 4",
        "finishIncomeState 0",
    });
}

TEST_CASE("Buying moves the card from the market to the player", "[adapter]")
{
    TestGame game(2);
    game.roll({ 4 });
    game.takeLog();

    game.logic().handleCardClickedForPurchase(CardId::Cafe);

    CHECK(game.takeLog() == QStringList{
        "sendBankLoosesCard Cafe",
        "sendPlayerGetsCard 0 Cafe",
        "sendPlayerBalanceChanged 0 1",
        "finishPurchaseState 0",
        "finishWaitState 1",
    });
}

TEST_CASE("A purchase the rules refuse explains why", "[adapter]")
{
    TestGame game(2);
    game.roll({ 4 });
    game.takeLog();

    game.logic().handleCardClickedForPurchase(CardId::Mine);

    CHECK(game.takeLog() == QStringList{ "sendCardPurchaseFailed 0 15 This card is too expensive." });
    CHECK(game.logic().currentPlayerId() == 0);
}

TEST_CASE("Actions out of turn change nothing", "[adapter]")
{
    TestGame game(2);
    game.takeLog();

    game.logic().handleSkipButtonClicked();
    game.logic().handleRollDiceButtonClicked(2); // no Railway Station

    CHECK(game.takeLog().isEmpty());
    CHECK(game.state().phase == Phase::Roll);
}

TEST_CASE("Amusement Park: the same player goes again", "[adapter]")
{
    auto state = Game::initialState(2);
    state.players[0].cards[index(CardId::RailwayStation)] = 1;
    state.players[0].cards[index(CardId::AmusementPark)] = 1;
    TestGame game(state);
    game.roll({ 2, 2 });
    game.takeLog();

    game.logic().handleSkipButtonClicked();

    CHECK(game.takeLog() == QStringList{
        "finishPurchaseState 0",
        "sendRollTwoDiceAvailable 0",
        "finishWaitState 0",
    });
}

TEST_CASE("Radio Tower: the window is asked, and income waits for the answer", "[adapter]")
{
    auto state = Game::initialState(2);
    state.players[0].cards[index(CardId::RadioTower)] = 1;
    TestGame game(state);
    game.takeLog();

    game.roll({ 1 });
    CHECK(game.takeLog() == QStringList{
        "sendDiceRollResult 0 1,0",
        "requestDiceRerollConfirmation 0 1,0",
    });

    game.logic().receiveDiceRerollResponse({ 1, 0 }, false);
    CHECK(game.takeLog() == QStringList{
        "sendPlayerBalanceChanged 0 4",
        "sendPlayerBalanceChanged 1 4",
        "finishIncomeState 0",
    });
}

TEST_CASE("Business Center: the window chooses a swap", "[adapter]")
{
    auto state = Game::initialState(3);
    state.players[0].cards[index(CardId::BusinessCenter)] = 1;
    state.players[0].cards[index(CardId::RailwayStation)] = 1;
    state.players[2].cards[index(CardId::Mine)] = 1;
    TestGame game(state);

    QStringList offered;
    QObject::connect(&game.logic(), &GameLogic::requestBusinessSwap,
                     [&offered](int, QStringList options) { offered = options; });

    game.roll({ 2, 4 });
    REQUIRE(game.state().phase == Phase::BusinessSwap);
    REQUIRE(offered.size() > 1);
    CHECK(offered.first() == "Keep my cards");

    const int choice = int(offered.indexOf("Give Bakery to Player C for Mine"));
    REQUIRE(choice > 0);
    game.takeLog();

    game.logic().receiveBusinessSwapChoice(choice);

    CHECK(game.takeLog() == QStringList{
        "sendPlayerLoosesCard 0 Bakery",
        "sendPlayerGetsCard 2 Bakery",
        "sendPlayerLoosesCard 2 Mine",
        "sendPlayerGetsCard 0 Mine",
        "finishIncomeState 0",
    });
    CHECK(game.state().players[0].has(CardId::Mine));
}

TEST_CASE("Business Center: keeping the cards", "[adapter]")
{
    auto state = Game::initialState(2);
    state.players[0].cards[index(CardId::BusinessCenter)] = 1;
    state.players[0].cards[index(CardId::RailwayStation)] = 1;
    TestGame game(state);
    game.roll({ 3, 3 });
    game.takeLog();

    game.logic().receiveBusinessSwapChoice(0);

    CHECK(game.takeLog() == QStringList{ "finishIncomeState 0" });
}

TEST_CASE("Building the last landmark wins", "[adapter]")
{
    auto state = Game::initialState(2);
    for (CardId id : { CardId::RailwayStation, CardId::ShoppingMall, CardId::AmusementPark }) {
        state.players[0].cards[index(id)] = 1;
    }
    state.players[0].coins = 22;
    TestGame game(state);
    game.roll({ 4 });
    game.takeLog();

    game.logic().handleCardClickedForPurchase(CardId::RadioTower);

    CHECK(game.takeLog() == QStringList{
        "sendBankLoosesCard Radio Tower",
        "sendPlayerGetsCard 0 Radio Tower",
        "sendPlayerBalanceChanged 0 0",
        "gameWon 0",
    });
}
