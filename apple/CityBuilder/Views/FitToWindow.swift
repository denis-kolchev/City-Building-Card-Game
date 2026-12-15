import SwiftUI

/// Shows the content as a whole, without scrolling: the content is laid out
/// wider than the room, as wide as it needs to fit the room's height, and
/// scaled down to the room's width. Never larger than its natural size.
struct FitToWindow<Content: View>: View {
    @ViewBuilder var content: Content
    @State private var scale: CGFloat = 1
    /// The room the table really has. SwiftUI also lays the table out for
    /// other sizes, such as the window's minimum size, only to measure it:
    /// a scale found for those would fight the real one.
    @State private var room: CGSize = .zero

    var body: some View {
        let layout = FitToWindowLayout(room: room) { fitted in
            // The layout finds the scale, the view draws it: on the next pass.
            guard abs(fitted - scale) > 0.001 else { return }
            DispatchQueue.main.async { scale = fitted }
        }
        layout {
            content.scaleEffect(scale, anchor: .top)
        }
        .onGeometryChange(for: CGSize.self) { $0.size } action: { room = $0 }
        .clipped()
    }
}

/// Finds the largest scale at which the content fits the room and lays the
/// content out for it; `FitToWindow` applies the scale.
struct FitToWindowLayout: Layout {
    /// The smallest scale, and the step of the scales tried: a few steps,
    /// so the table does not change its scale for every pixel.
    static var minimumScale: CGFloat { 0.3 }
    static var step: CGFloat { 0.025 }

    /// Only a layout for this size reports its scale.
    var room: CGSize
    var onScale: @MainActor (CGFloat) -> Void

    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize {
        proposal.replacingUnspecifiedDimensions()
    }

    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) {
        guard let content = subviews.first else { return }
        let scale = Self.scale(fitting: bounds.size, content)
        let width = bounds.width / scale
        let height = content.sizeThatFits(ProposedViewSize(width: width, height: nil)).height
        // Centered, so the scale about the top center keeps it in the room
        // in either layout direction.
        content.place(at: CGPoint(x: bounds.midX, y: bounds.minY), anchor: .top,
                      proposal: ProposedViewSize(width: width, height: height))
        guard bounds.size == room else { return }
        // SwiftUI lays views out on the main thread.
        MainActor.assumeIsolated { onScale(scale) }
    }

    /// The larger the scale, the narrower the layout and the taller the
    /// content: the first scale from the top that fits wins.
    private static func scale(fitting room: CGSize, _ content: LayoutSubview) -> CGFloat {
        guard room.width > 0, room.height > 0 else { return 1 }
        func scale(at step: Int) -> CGFloat { 1 - CGFloat(step) * Self.step }
        func fits(_ step: Int) -> Bool {
            let scale = scale(at: step)
            let size = content.sizeThatFits(ProposedViewSize(width: room.width / scale, height: nil))
            return size.height * scale <= room.height
        }

        let last = Int(((1 - minimumScale) / step).rounded())
        if fits(0) { return 1 }
        var tooLarge = 0
        var fitting = last
        while fitting - tooLarge > 1 {
            let middle = (tooLarge + fitting) / 2
            if fits(middle) {
                fitting = middle
            } else {
                tooLarge = middle
            }
        }
        return scale(at: fitting)
    }
}
