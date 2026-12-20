import Foundation
import SwiftUI

#if os(macOS)
import AppTraverseMacBridge
#elseif os(iOS)
import AppTraverseIosBridge
#endif

public struct AppleControlID: LayoutValueKey {
    public static let defaultValue: UInt32 = 0
}

public struct AppleConstraintLayout: Layout {
    let definition: ATAppleWindowLayout
    let viewport: CGSize
    let compactDefinition: ATAppleWindowLayout?
    private let fitsContent: Bool

    public init(definition: ATAppleWindowLayout, viewport: CGSize,
                compactDefinition: ATAppleWindowLayout? = nil) {
        self.definition = definition
        self.viewport = viewport
        self.compactDefinition = compactDefinition
        fitsContent = false
    }

    init(definition: ATAppleWindowLayout, fittingWidth: CGFloat) {
        self.definition = definition
        viewport = CGSize(width: fittingWidth, height: 0)
        compactDefinition = nil
        fitsContent = true
    }

    public func makeCache(subviews: Subviews) -> ATAppleLayoutResult? { nil }

    public func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews,
                      cache: inout ATAppleLayoutResult?) -> CGSize {
        let result = solve(subviews)
        cache = result
        return result.contentSize
    }

    public func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize,
                       subviews: Subviews, cache: inout ATAppleLayoutResult?) {
        let result = cache ?? solve(subviews)
        for view in subviews {
            let frame = result.frame(forControl: view[AppleControlID.self])
            view.place(at: CGPoint(x: bounds.minX + frame.minX, y: bounds.minY + frame.minY),
                       anchor: .topLeading,
                       proposal: ProposedViewSize(width: frame.width, height: frame.height))
        }
    }

    private func solve(_ subviews: Subviews) -> ATAppleLayoutResult {
        let controls = subviews.map { (id: $0[AppleControlID.self], view: $0) }
        let measure: (UInt32, Double) -> CGSize = {
            id, width in
            let view = controls.first { $0.id == id }!.view
            let proposal = width < 0 ? ProposedViewSize.unspecified :
                ProposedViewSize(width: width, height: nil)
            return view.sizeThatFits(proposal)
        }
        let ids = controls.map { NSNumber(value: $0.id) }
        let result = definition.solveViewport(viewport, controlIDs: ids, measure: measure)
        if fitsContent {
            let width = min(viewport.width, CGFloat(result.preferredWidth.rounded(.up)))
            if width < viewport.width {
                // Measure the wrapped height again at the chosen width.
                return definition.solveViewport(CGSize(width: width, height: 0),
                                                controlIDs: ids, measure: measure)
            }
        }
        if let compactDefinition, result.preferredWidth > viewport.width {
            return compactDefinition.solveViewport(viewport, controlIDs: ids, measure: measure)
        }
        return result
    }
}
