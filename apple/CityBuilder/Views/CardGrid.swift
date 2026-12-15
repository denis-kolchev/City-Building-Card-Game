import SwiftUI

/// Cards in rows, as a grid of adaptive columns: as many columns of at least
/// `minimum` as fit, each at most `maximum` wide. Unlike LazyVGrid it is
/// measured for the width it is offered, so a table fitted into the window
/// knows how tall it gets at each width.
struct CardGrid: Layout {
    var minimum: CGFloat
    var maximum: CGFloat
    var spacing: CGFloat
    var rowSpacing: CGFloat
    /// Where the columns go when they do not fill the width.
    var alignment: HorizontalAlignment = .center

    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize {
        // No width or an infinite one, as a stack probes with: one row.
        let width = proposal.width.flatMap { $0.isFinite ? $0 : nil } ?? idealWidth(subviews.count)
        let columns = columns(for: width)
        let height = rowHeights(subviews, columns).reduce(0, +)
            + rowSpacing * CGFloat(max(rows(subviews.count, columns.count) - 1, 0))
        return CGSize(width: width, height: height)
    }

    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) {
        let columns = columns(for: bounds.width)
        let used = columns.width * CGFloat(columns.count) + spacing * CGFloat(columns.count - 1)
        let left = alignment == .leading ? bounds.minX : bounds.minX + max((bounds.width - used) / 2, 0)
        var y = bounds.minY
        for (row, height) in rowHeights(subviews, columns).enumerated() {
            for column in 0..<columns.count {
                let index = row * columns.count + column
                guard index < subviews.count else { break }
                let x = left + CGFloat(column) * (columns.width + spacing) + columns.width / 2
                subviews[index].place(at: CGPoint(x: x, y: y + height / 2), anchor: .center,
                                      proposal: ProposedViewSize(width: columns.width, height: nil))
            }
            y += height + rowSpacing
        }
    }

    private func idealWidth(_ count: Int) -> CGFloat {
        CGFloat(count) * minimum + CGFloat(max(count - 1, 0)) * spacing
    }

    private func columns(for width: CGFloat) -> (count: Int, width: CGFloat) {
        let count = max(1, Int((width + spacing) / (minimum + spacing)))
        let fill = (width - spacing * CGFloat(count - 1)) / CGFloat(count)
        return (count, max(minimum, min(maximum, fill)))
    }

    private func rows(_ count: Int, _ columns: Int) -> Int {
        (count + columns - 1) / columns
    }

    private func rowHeights(_ subviews: Subviews, _ columns: (count: Int, width: CGFloat)) -> [CGFloat] {
        (0..<rows(subviews.count, columns.count)).map { row in
            let range = (row * columns.count)..<min((row + 1) * columns.count, subviews.count)
            return range.map {
                subviews[$0].sizeThatFits(ProposedViewSize(width: columns.width, height: nil)).height
            }.max() ?? 0
        }
    }
}

/// The players' tables: equal columns, each table as tall as it needs.
struct BoardColumns: Layout {
    var columns: Int
    var spacing: CGFloat

    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize {
        let ideal = subviews.map { $0.sizeThatFits(.unspecified).width }.max() ?? 0
        let width = proposal.width.flatMap { $0.isFinite ? $0 : nil }
            ?? ideal * CGFloat(columns) + spacing * CGFloat(columns - 1)
        let heights = rowHeights(subviews, columnWidth(width))
        return CGSize(width: width, height: heights.reduce(0, +) + spacing * CGFloat(max(heights.count - 1, 0)))
    }

    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) {
        let width = columnWidth(bounds.width)
        var y = bounds.minY
        for (row, height) in rowHeights(subviews, width).enumerated() {
            for column in 0..<columns {
                let index = row * columns + column
                guard index < subviews.count else { break }
                subviews[index].place(at: CGPoint(x: bounds.minX + CGFloat(column) * (width + spacing), y: y),
                                      anchor: .topLeading, proposal: ProposedViewSize(width: width, height: nil))
            }
            y += height + spacing
        }
    }

    private func columnWidth(_ width: CGFloat) -> CGFloat {
        max((width - spacing * CGFloat(columns - 1)) / CGFloat(columns), 0)
    }

    private func rowHeights(_ subviews: Subviews, _ width: CGFloat) -> [CGFloat] {
        stride(from: 0, to: subviews.count, by: columns).map { start in
            (start..<min(start + columns, subviews.count)).map {
                subviews[$0].sizeThatFits(ProposedViewSize(width: width, height: nil)).height
            }.max() ?? 0
        }
    }
}
