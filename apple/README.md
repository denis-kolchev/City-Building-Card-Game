# City Builder for Mac

A SwiftUI app over the C++ rules in `core/`: 2 to 4 players take turns on one Mac.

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
| `CityBuilder/Views/` | Setup, the table (market, players' tables, dice, event log), the Radio Tower and Business Center dialogs, the victory screen. |
| `CityBuilder/Localizable.xcstrings` | English and Russian. Card names and descriptions live here, under `card.<key>.name` and `card.<key>.description`. |
| `CityBuilderTests/` | Model tests, including whole 2, 3 and 4 player games. |

The Xcode project has three targets: `CBCGCore` (a static library built from `core/src` and `CoreBridge/src`), the `CityBuilder` app with C++ interop on, and `CityBuilderTests`.

## Debug autoplay

Debug builds can play random moves until a dialog opens, to check it quickly:

```bash
open CityBuilder.app --args -autoplay swap     # or reroll, or win
```

Add `-AppleLanguages '(ru)'` to see the Russian texts.
