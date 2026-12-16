# City Builder

**Build all four landmarks before the other mayors do.**

City Builder is a fast card game about growing a small town. Roll the dice, collect
income from your buildings, buy new ones and race your rivals to finish four landmarks.
Play with friends on one computer, against bots, or over the local network.

The game is inspired by the board game *Machi Koro*.

**Read in:** English | [Русский](README.ru.md)

![The game table](documents/table.png)

## Contents

- [Features](#features)
- [Download](#download)
- [Quick start](#quick-start)
- [How to play](#how-to-play)
- [The cards](#the-cards)
- [Playing over the network](#playing-over-the-network)
- [Building from source](#building-from-source)

## Features

- **2 to 4 players** at one table: people, bots or players on other computers, in any mix.
- **Computer players** of three levels: Easy, Normal and Hard.
- **Network game** in the local network. Games are found automatically, no address to type.
  If a player drops out, a bot takes their seat until they reconnect.
- **Windows, Linux and macOS** play together at the same table.
- **Six languages:** English, Russian, Spanish, French, Chinese and Arabic.
- An **event log** that shows every roll, payment and purchase.
- **Fit Table to Window** (View menu) scales the whole table to your screen, no scrolling.

## Download

Ready-made builds are in the [`release`](release) folder:

- **Windows:** [Machi Koro Inspired.rar](release/Machi%20Koro%20Inspired.rar): unpack it and run the game.
- **macOS:** [Machi Koro Inspired.dmg](release/Machi%20Koro%20Inspired.dmg): open it and drag the app to Applications.

To get the newest version, [build it from source](#building-from-source).

## Quick start

![Setup screen](documents/setup.png)

1. Choose the number of players: **2**, **3** or **4**.
2. Type a name for each player and choose who plays the seat:
   - **Human**: a person at this computer;
   - **Easy / Normal / Hard Bot**: a computer player;
   - **Network Player**: a person at another computer (see [network game](#playing-over-the-network)).
3. Press **Start Game**.

To join someone else's game, press **Join a Network Game…** instead.

## How to play

### Goal

Each player starts with a **Wheat Field**, a **Bakery** and **3 coins**. The first player to
build all four landmarks wins:

| Landmark | Cost | Effect |
| --- | --- | --- |
| Railway Station | 4 | You may roll 2 dice instead of 1. |
| Shopping Mall | 10 | Your cafés and shops bring 1 more coin each. |
| Amusement Park | 16 | Roll a double and you get another turn. |
| Radio Tower | 22 | Once a turn you may reroll the dice. |

### A turn

The player whose name is shown under **Turn** on the right is the active player.

1. **Roll.** Press **Roll 1 Die**. With the Railway Station you may press **Roll 2 Dice**;
   then the sum counts.
2. **Collect income.** Every card whose number matches the roll works, for all players,
   not only the one who rolled. Coins move automatically; the **Events** list on the right
   shows who got what and why.
3. **Build.** Buy **one** card from the **Market** or one of your landmarks, if you have the
   coins. Or skip. The price is in the lower right corner of each card.

Then the turn passes to the next player.

![Late game: landmarks lit up, cards stacked](documents/late_game.png)

Grey landmarks are not built yet; built ones turn colorful. Several copies of a card stack
up and show **×2**, **×3**… on the corner: each copy pays separately. The number under a
market card says how many are left.

### Who pays first

When one roll activates several kinds of cards, they work in this order:

1. **Red** cards: the roller pays their owners.
2. **Blue** and **green** cards: income from the bank.
3. **Purple** cards: the roller takes coins from other players.

A player who cannot pay in full pays what they have; the bank does not cover the rest.
If several players are owed, they are paid in reverse turn order.

### Winning

When someone finishes their fourth landmark, the game ends and shows the final score.
Choose **Play Again** for a rematch with the same players or **New Game** to set up a new one.

![Victory screen](documents/victory.png)

## The cards

Each card shows the **dice number** on top, **when it works** at the bottom left, and its
**price** at the bottom right.

| Color | Works on | Kind |
| --- | --- | --- |
| 🔵 Blue | Anyone's turn | Primary industry: income from the bank |
| 🟢 Green | Your turn | Shops and factories: income from the bank |
| 🔴 Red | Others' turns | Cafés: take coins from the player who rolled |
| 🟣 Purple | Your turn | Major buildings: take coins from opponents. Only one of each per player |

| Dice | Card | Price | Effect |
| --- | --- | --- | --- |
| 1 | 🔵 Wheat Field | 1 | Get 1 coin from the bank. |
| 2 | 🔵 Animal Farm | 1 | Get 1 coin from the bank. |
| 2–3 | 🟢 Bakery | 1 | Get 1 coin from the bank. |
| 3 | 🔴 Cafe | 2 | Take 1 coin from the player who rolled. |
| 4 | 🟢 Shop | 2 | Get 3 coins from the bank. |
| 5 | 🔵 Forest | 3 | Get 1 coin from the bank. |
| 6 | 🟣 Stadium | 6 | Take 2 coins from every other player. |
| 6 | 🟣 TV Center | 7 | Take 5 coins from the richest opponent. |
| 6 | 🟣 Business Center | 8 | Swap one of your establishments for an opponent's. Purple cards and landmarks cannot be swapped. |
| 7 | 🟢 Cheese Factory | 5 | Get 3 coins for each of your Animal Farms. |
| 8 | 🟢 Furniture Factory | 3 | Get 3 coins for each of your Forests and Mines. |
| 9 | 🔵 Mine | 6 | Get 5 coins from the bank. |
| 9–10 | 🔴 Restaurant | 3 | Take 2 coins from the player who rolled. |
| 10 | 🔵 Apple Orchard | 3 | Get 3 coins from the bank. |
| 11–12 | 🟢 Fruit Market | 2 | Get 2 coins for each of your Wheat Fields and Apple Orchards. |

Click any card on the table to read its full description.

## Playing over the network

**Hosting a game**

1. On the setup screen, set one or more seats to **Network Player**.
2. Press **Start Game**. The table opens and waits for the other players.
3. When every network seat is taken, press **Start Game** in the lobby.

**Joining a game**

1. Press **Join a Network Game…**.
2. Games in your local network appear in the list by themselves: press **Join**.
   For a game in another network, type the address and port shown on the host's screen.

If you lose the connection, your seat is kept: a bot plays for you until you come back.

**Firewall.** The game uses TCP port **47820** for play and UDP port **47821** to find games.
When you host, the game checks your firewall and tells you what to allow:

- **Windows** asks once whether the game may use the network: allow it on private networks.
- **macOS** asks for local network access the first time.
- **Linux** with ufw or firewalld: open both ports.

## Building from source

You need **Qt 6** (Widgets and Network), **CMake 3.16+** and a **C++20** compiler.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
```

```bash
cmake --build build
```

Then run `CityBuildingCardGame` from the `build` folder. You can also open `CMakeLists.txt`
in Qt Creator and press Run.

Tests are built by default (turn them off with `-DCBCG_BUILD_TESTS=OFF`):

```bash
ctest --test-dir build
```

The native Mac app lives in [`apple/`](apple); see [apple/README.md](apple/README.md) for how to
build it and how the bots work.

### Project layout

| Folder | What's inside |
| --- | --- |
| `core/` | The game rules and bots in plain C++20, without Qt |
| `logic/` | The Qt game session over the rules |
| `net/` | The network game: host, client, LAN discovery |
| `ui/` | The Qt interface |
| `apple/` | The native SwiftUI app for macOS |
| `translations/` | Interface translations |
| `tests/` | Tests for the Qt app |
