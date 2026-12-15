// The card texts from the INI and the numbers from the rules.

#include "carddataconfigreader.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("The catalog has a text and a picture for every card", "[catalog]")
{
    CardDataConfigReader reader;
    REQUIRE(reader.isConfigDataReady());

    const CardCatalog catalog = reader.readCatalog();

    REQUIRE(catalog.size() == cbcg::kCardCount);
    for (const cbcg::CardInfo& info : cbcg::kCards) {
        CAPTURE(cbcg::index(info.id));
        const auto card = catalog.value(info.id);
        REQUIRE(card != nullptr);
        CHECK(card->id() == info.id);
        CHECK_FALSE(card->title().startsWith("Card "));
        CHECK_FALSE(card->description().isEmpty());
        CHECK(card->imagePath().startsWith(":/images/"));
        CHECK(card->price() == info.price);
    }
}

TEST_CASE("Display cards keep what the widgets expect", "[catalog]")
{
    const CardCatalog catalog = CardDataConfigReader().readCatalog();

    CHECK(catalog.value(CardId::Cafe)->title() == "Cafe");
    CHECK(catalog.value(CardId::RadioTower)->activationValues() == QSet<int>{ 0 });
    CHECK(catalog.value(CardId::Bakery)->activationValues() == QSet<int>{ 2, 3 });
    CHECK(catalog.value(CardId::Stadium)->activationValues() == QSet<int>{ 6 });
    CHECK(catalog.value(CardId::Stadium)->type() == CardType::Landmark);
    CHECK(catalog.value(CardId::WheatField)->type() == CardType::Agricultural);
    CHECK(catalog.value(CardId::Restaurant)->type() == CardType::Dining);
}
