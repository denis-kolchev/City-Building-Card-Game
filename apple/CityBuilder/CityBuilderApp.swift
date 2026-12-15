import SwiftUI

@main
struct CityBuilderApp: App {
    @State private var model = GameModel()

    var body: some Scene {
        WindowGroup {
            RootView()
                .environment(model)
        }
        .defaultSize(width: 1280, height: 820)
        .commands {
            CommandGroup(replacing: .newItem) {
                Button("New Game") { model.leave() }
                    .keyboardShortcut("n")
                    .disabled(!model.isPlaying)
            }
        }
    }
}

struct RootView: View {
    @Environment(GameModel.self) private var model

    var body: some View {
        Group {
            if model.isPlaying {
                GameView()
            } else {
                SetupView()
            }
        }
        .frame(minWidth: 1000, minHeight: 680)
        #if DEBUG
        .task {
            if let target = GameModel.autoplayTarget, !model.isPlaying {
                model.autoplay(until: target, names: ["Anna", "Boris", "Vera"])
            }
        }
        #endif
    }
}
