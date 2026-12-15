import SwiftUI

/// The dice of the last roll, with a short tumble when they change.
struct DiceView: View {
    let dice: [Int]
    let rollCount: Int
    var size: CGFloat = 52

    @State private var shown: [Int] = []
    @State private var tumbling = false

    var body: some View {
        HStack(spacing: size * 0.25) {
            if shown.isEmpty {
                DieFace(value: 0, size: size)
            } else {
                ForEach(Array(shown.enumerated()), id: \.offset) { _, value in
                    DieFace(value: value, size: size)
                        .rotationEffect(.degrees(tumbling ? Double.random(in: -25...25) : 0))
                }
            }
        }
        .onAppear { shown = dice }
        .onChange(of: rollCount) { tumble() }
        .onChange(of: dice) { if !tumbling { shown = dice } }
    }

    /// A few random faces first, then the real result.
    private func tumble() {
        guard !dice.isEmpty else { shown = []; return }
        tumbling = true
        let target = dice
        Task { @MainActor in
            for _ in 0..<6 {
                withAnimation(.easeInOut(duration: 0.06)) {
                    shown = target.map { _ in Int.random(in: 1...6) }
                }
                try? await Task.sleep(for: .milliseconds(60))
            }
            withAnimation(.spring(duration: 0.25)) {
                shown = target
                tumbling = false
            }
        }
    }
}

/// One die with pips; 0 draws an empty die.
struct DieFace: View {
    let value: Int
    var size: CGFloat = 52

    private static let pips: [Int: [(CGFloat, CGFloat)]] = [
        1: [(0.5, 0.5)],
        2: [(0.27, 0.27), (0.73, 0.73)],
        3: [(0.27, 0.27), (0.5, 0.5), (0.73, 0.73)],
        4: [(0.27, 0.27), (0.73, 0.27), (0.27, 0.73), (0.73, 0.73)],
        5: [(0.27, 0.27), (0.73, 0.27), (0.5, 0.5), (0.27, 0.73), (0.73, 0.73)],
        6: [(0.27, 0.25), (0.73, 0.25), (0.27, 0.5), (0.73, 0.5), (0.27, 0.75), (0.73, 0.75)],
    ]

    var body: some View {
        ZStack {
            RoundedRectangle(cornerRadius: size * 0.2, style: .continuous)
                .fill(.white)
                .shadow(color: .black.opacity(0.25), radius: 2, y: 1)
            RoundedRectangle(cornerRadius: size * 0.2, style: .continuous)
                .strokeBorder(.black.opacity(0.15), lineWidth: 1)
            if value == 0 {
                Text("?")
                    .font(.system(size: size * 0.5, weight: .bold, design: .rounded))
                    .foregroundStyle(.black.opacity(0.25))
            }
            ForEach(Array((Self.pips[value] ?? []).enumerated()), id: \.offset) { _, pip in
                Circle()
                    .fill(value == 1 ? Color.red : Color.black)
                    .frame(width: size * 0.18, height: size * 0.18)
                    .position(x: pip.0 * size, y: pip.1 * size)
            }
        }
        .frame(width: size, height: size)
        .accessibilityLabel(value == 0 ? Text("No roll yet") : Text("\(value)"))
    }
}

#Preview {
    VStack {
        DiceView(dice: [3, 5], rollCount: 0)
        DiceView(dice: [], rollCount: 0)
    }
    .padding()
}
