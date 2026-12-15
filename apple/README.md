# City Builder for Mac

A SwiftUI app over the C++ rules in `core/`: 2 to 4 players take turns on one Mac or over the network. Any seat can be a person, a person at another computer, or a computer player. A Mac plays with the Qt app on Windows and Linux at the same table.

## Build and run

Open `CityBuilder.xcodeproj` in Xcode 16 or later and run the `CityBuilder` scheme, or:

```bash
xcodebuild -project apple/CityBuilder.xcodeproj -scheme CityBuilder test
```

The app needs macOS 14.

## Layout

| Path | What |
| --- | --- |
| `CoreBridge/` | `CBCGBridge.h`: a narrow C++ facade over `cbcg::Game` for Swift. Plain methods, flat `Event` structs, cards as ints. Nothing from `core/include` crosses into Swift. |
| `CityBuilder/Model/` | `Card` (card data from the core) and `GameModel`, the `@Observable` model that sends commands and refreshes its state after each command's events. |
| `CityBuilder/Network/` | The network game: `NetHost` and `NetClient` over Network.framework, `LanDiscovery` (UDP broadcast), `NetMessages` (the Qt app's line protocol), `NetPlay` (what the screens show). |
| `CityBuilder/Views/` | Setup, the network lobby, the table (market, players' tables, dice, event log), the Radio Tower and Business Center dialogs, the victory screen. |
| `CityBuilder/Localizable.xcstrings` | English, Arabic, Chinese, French, Russian, and Spanish. Card names and descriptions live here, under `card.<key>.name` and `card.<key>.description`. |
| `CityBuilderTests/` | Model tests, including whole 2, 3 and 4 player games, and network games between two models. |

The Xcode project has three targets: `CBCGCore` (a static library built from `core/src` and `CoreBridge/src`), the `CityBuilder` app with C++ interop on, and `CityBuilderTests`.

## Computer players

On the setup screen each seat is a person or a bot: Easy, Normal or Hard. The bots live in the core (`core/include/cbcg/bot.h`), the app only asks them for a move:

- **Normal** works out the coins each roll brings everyone, with the rules themselves, and builds what brings all four landmarks soonest.
- **Easy** thinks the same way but often settles for a worse card.
- **Hard** plays its five best-looking choices to the end of the game 40 times each, with random dice, and builds the one that wins most often.

A bot moves a step at a time with a short pause (`GameModel.botDelay`), thinking on a background thread. The Hard bot needs about half a second per build in a Release build and several seconds in Debug.

Bot tournaments, from the repository root:

```bash
cmake -S core -B build-core -DCMAKE_BUILD_TYPE=Release && cmake --build build-core
build-core/bot_arena hard normal -g 200
```

| Match | Wins |
| --- | --- |
| Normal vs Easy, 2 players | 73% / 27% |
| Hard vs Normal, 2 players | 62% / 38% |
| Hard vs 3 Normal, 4 players | 39% / 17–25% each |

## Network game

Choose **Network Player** for a seat on the setup screen and press **Start Game**: this Mac opens a table on TCP port 47820 and waits in the lobby. The others press **Join a Network Game…**, pick the table from the list or type the host's address, and join. The host presses **Start Game** in the lobby once every network seat is taken.

The host is authoritative, as in the Qt app: a player at another computer sends a move, the host applies it with its own dice and sends everyone the turn with the dice and a hash of the new state. The others replay the turn and ask for the whole state when the hash differs. A player who loses the connection gets 20 seconds to come back to the same seat; a bot plays for them meanwhile.

Tables answer on UDP port 47821 to `cbcg-find` broadcasts. The app has the `com.apple.security.network.client` and `network.server` entitlements and asks for local network access the first time.

The wire format lives in two places: `core/include/cbcg/protocol.h` (commands, turns, states; Swift gets them through `CoreBridge`) and `net/netmessages.h` (the lines around them; `NetMessages.swift` is its port). Change both apps together.

To check a Mac against the Qt app, build the Qt peer and run the two interop tests:

```bash
cmake --build build --target cbcg_net_peer
build/tests/cbcg_net_peer --host 47990 &
TEST_RUNNER_CBCG_QT_HOST=127.0.0.1:47990 xcodebuild -project apple/CityBuilder.xcodeproj -scheme CityBuilder test "-only-testing:CityBuilderTests/NetworkTests/joinsAQtHost()"
```

```bash
build/tests/cbcg_net_peer --join-found &
TEST_RUNNER_CBCG_QT_JOINS=47991 xcodebuild -project apple/CityBuilder.xcodeproj -scheme CityBuilder test "-only-testing:CityBuilderTests/NetworkTests/hostsAQtClient()"
```

Each side plays a whole game and prints the winner and the hash of the final state; they have to match.

## Debug autoplay

Debug builds can play random moves until a dialog opens, to check it quickly:

```bash
open CityBuilder.app --args -autoplay swap     # or reroll, or win
```

The app follows the macOS interface language on first launch. Choose a language from the **Language** menu to change it later. The selection is saved for this app.
