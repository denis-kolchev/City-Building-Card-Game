import SwiftUI

@main
struct CityBuilderApp: App {
    @State private var model = GameModel()
    @AppStorage("interfaceLanguage") private var interfaceLanguage = Self.systemLanguage
    @AppStorage(GameView.fitToWindowKey) private var fitTableToWindow = false

    private static let supportedLanguages = ["en", "ar", "zh", "fr", "ru", "es"]
    private static var systemLanguage: String {
        let language = Locale.preferredLanguages.first.map { String($0.prefix(2)) } ?? "en"
        return supportedLanguages.contains(language) ? language : "en"
    }

    var body: some Scene {
        WindowGroup {
            RootView()
                .environment(model)
                .environment(\.locale, Locale(identifier: interfaceLanguage))
                .environment(\.layoutDirection, interfaceLanguage == "ar" ? .rightToLeft : .leftToRight)
        }
        .defaultSize(width: 1280, height: 820)
        .commands {
            // In the View menu.
            CommandGroup(after: .toolbar) {
                Toggle(AppLanguage.localized("Fit Table to Window"), isOn: $fitTableToWindow)
            }
            CommandMenu("Language") {
                Picker("Language", selection: $interfaceLanguage) {
                    Text("English").tag("en")
                    Text("العربية").tag("ar")
                    Text("中文").tag("zh")
                    Text("Français").tag("fr")
                    Text("Русский").tag("ru")
                    Text("Español").tag("es")
                }
            }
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
