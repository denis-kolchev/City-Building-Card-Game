#pragma once

// The cards of the base game: ids, colors, prices and the dice that activate
// them. Names, descriptions and pictures belong to the user interface.

#include <array>
#include <cstdint>

namespace cbcg {

enum class CardId : std::uint8_t {
    // Landmarks
    RailwayStation   = 0,
    ShoppingMall     = 1,
    AmusementPark    = 2,
    RadioTower       = 3,
    // Establishments
    WheatField       = 4,
    AnimalFarm       = 5,
    Bakery           = 6,
    Cafe             = 7,
    Shop             = 8,
    Forest           = 9,
    Stadium          = 10,
    TVCenter         = 11,
    BusinessCenter   = 12,
    CheeseFactory    = 13,
    FurnitureFactory = 14,
    Mine             = 15,
    Restaurant       = 16,
    AppleOrchard     = 17,
    FruitMarket      = 18,

    None             = 19, // no card; not part of the game
};

inline constexpr int kCardCount = 19;

/// When a card pays, in activation order.
enum class CardColor : std::uint8_t {
    Landmark, // never activated by dice; gives an ability
    Red,      // takes coins from the active player, on the other players' turns
    Green,    // pays its owner on their own turn
    Blue,     // pays its owner on every turn
    Purple,   // major establishment: owner's turn only, one copy per player
};

/// The symbol on the card. Some cards count cards with a given symbol.
enum class CardType : std::uint8_t {
    Agricultural, // wheat
    Farm,         // cow
    Shop,         // bread
    Dining,       // cup
    Mining,       // gear
    Production,   // factory
    Fruit,        // fruit market
    Major,        // purple tower
    Landmark,
};

struct CardInfo {
    CardId id;
    CardColor color;
    CardType type;
    int price;
    int rollMin; // 0 for landmarks
    int rollMax;

    constexpr bool activatesOn(int roll) const { return rollMin != 0 && roll >= rollMin && roll <= rollMax; }
};

inline constexpr std::array<CardInfo, kCardCount> kCards = {{
    { CardId::RailwayStation,   CardColor::Landmark, CardType::Landmark,      4,  0,  0 },
    { CardId::ShoppingMall,     CardColor::Landmark, CardType::Landmark,     10,  0,  0 },
    { CardId::AmusementPark,    CardColor::Landmark, CardType::Landmark,     16,  0,  0 },
    { CardId::RadioTower,       CardColor::Landmark, CardType::Landmark,     22,  0,  0 },
    { CardId::WheatField,       CardColor::Blue,     CardType::Agricultural,  1,  1,  1 },
    { CardId::AnimalFarm,       CardColor::Blue,     CardType::Farm,          1,  2,  2 },
    { CardId::Bakery,           CardColor::Green,    CardType::Shop,          1,  2,  3 },
    { CardId::Cafe,             CardColor::Red,      CardType::Dining,        2,  3,  3 },
    { CardId::Shop,             CardColor::Green,    CardType::Shop,          2,  4,  4 },
    { CardId::Forest,           CardColor::Blue,     CardType::Mining,        3,  5,  5 },
    { CardId::Stadium,          CardColor::Purple,   CardType::Major,         6,  6,  6 },
    { CardId::TVCenter,         CardColor::Purple,   CardType::Major,         7,  6,  6 },
    { CardId::BusinessCenter,   CardColor::Purple,   CardType::Major,         8,  6,  6 },
    { CardId::CheeseFactory,    CardColor::Green,    CardType::Production,    5,  7,  7 },
    { CardId::FurnitureFactory, CardColor::Green,    CardType::Production,    3,  8,  8 },
    { CardId::Mine,             CardColor::Blue,     CardType::Mining,        6,  9,  9 },
    { CardId::Restaurant,       CardColor::Red,      CardType::Dining,        3,  9, 10 },
    { CardId::AppleOrchard,     CardColor::Blue,     CardType::Agricultural,  3, 10, 10 },
    { CardId::FruitMarket,      CardColor::Green,    CardType::Fruit,         2, 11, 12 },
}};

constexpr const CardInfo& cardInfo(CardId id) { return kCards[static_cast<int>(id)]; }

constexpr int index(CardId id) { return static_cast<int>(id); }

constexpr bool isLandmark(CardId id) { return cardInfo(id).color == CardColor::Landmark; }

constexpr bool isMajor(CardId id) { return cardInfo(id).color == CardColor::Purple; }

inline constexpr std::array<CardId, 4> kLandmarks = {
    CardId::RailwayStation, CardId::ShoppingMall, CardId::AmusementPark, CardId::RadioTower,
};

/// Copies of each ordinary establishment in the market at the start.
inline constexpr int kEstablishmentSupply = 6;

} // namespace cbcg
