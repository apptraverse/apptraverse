import SwiftUI
#if os(macOS)
import AppKit
#else
import UIKit
#endif

public struct AppleTranscriptRow: Equatable {
    public let id: String
    public let text: String
    public init(id: String, text: String) { self.id = id; self.text = text }
}

public struct AppleTextScrollAnchor: Equatable {
    public let id: String
    public let utf8Offset: UInt32
    public init(id: String, utf8Offset: UInt32) { self.id = id; self.utf8Offset = utf8Offset }
}

// Runtime-only bridge for the host's publication/checkpoint/teardown boundary.
// The native editor and its coordinator remain owned by SwiftUI.
public final class AppleTranscriptScrollHandle {
    private weak var coordinator: TranscriptCoordinator?
    public init() {}
    fileprivate func bind(_ value: TranscriptCoordinator) { coordinator = value }
    public func flushObservation() { coordinator?.flushObservation() }
    fileprivate func keyboardInput() { coordinator?.userInput() }
    fileprivate func accessibilityScroll(_ edge: Edge) { coordinator?.accessibilityScroll(edge) }
}

// SwiftUI owns the editor, text and layout. The attachment supplies read-only
// selection and character/scroll geometry absent from SwiftUI on macOS 13.
public struct AppleReadOnlyTranscript: View {
    private let rows: [AppleTranscriptRow]
    private let anchor: AppleTextScrollAnchor
    private let label: String
    private let identifier: String
    private let observe: (AppleTextScrollAnchor) -> Void
    private let handle: AppleTranscriptScrollHandle

    public init(rows: [AppleTranscriptRow], anchor: AppleTextScrollAnchor,
                label: String, identifier: String, handle: AppleTranscriptScrollHandle,
                observe: @escaping (AppleTextScrollAnchor) -> Void) {
        self.rows = rows; self.anchor = anchor; self.label = label
        self.identifier = identifier; self.observe = observe; self.handle = handle
    }

    public var body: some View {
        // A transcript is a viewport, not an intrinsic-height document. The
        // shared solver supplies its rectangle; native text scrolls inside it.
        GeometryReader { viewport in
            TextEditor(text: .constant(rows.map(\.text).joined(separator: "\n")))
                .font(.body)
                .scrollContentBackground(.hidden)
                .frame(width: viewport.size.width, height: viewport.size.height)
                .background(TranscriptAttachment(rows: rows, anchor: anchor, label: label,
                    identifier: identifier, handle: handle, observe: observe))
                .accessibilityLabel(label)
                .accessibilityScrollAction { handle.accessibilityScroll($0) }
                #if os(iOS)
                .onKeyPress(phases: [.down, .repeat, .up]) { _ in
                    handle.keyboardInput(); return .ignored
                }
                #endif
        }
    }

}

#if os(macOS)
private typealias TranscriptTextView = NSTextView
private typealias TranscriptMarkerBase = NSView
#else
private typealias TranscriptTextView = UITextView
private typealias TranscriptMarkerBase = UIView
#endif

fileprivate final class TranscriptCoordinator {
    private struct Span {
        let row: AppleTranscriptRow
        let start: Int
        let length: Int
    }
    private var rows: [AppleTranscriptRow] = []
    private var spans: [Span] = []
    private var content = ""
    private var anchor = AppleTextScrollAnchor(id: "", utf8Offset: 0)
    private var pending: AppleTextScrollAnchor?
    private var observe: (AppleTextScrollAnchor) -> Void
    private var label: String
    private var identifier: String
    private weak var textView: TranscriptTextView?
    private var notifications: [NSObjectProtocol] = []
    private var viewport = CGSize.zero
    private var restoreQueued = false
    private var observationQueued = false
    private var applying = false
    private var active = true
    private var layoutEpoch: UInt64 = 0
    private var inputEpoch: UInt64 = 0
    private var inputLayoutEpoch: UInt64?
    private var lastInputLayoutEpoch: UInt64?
    private var needsRestore = false
    private var lastPosition: CGPoint?
    private var restoreEpoch: UInt64 = 0
    private var observations: [NSKeyValueObservation] = []
    #if os(macOS)
    private weak var clip: NSClipView?
    private var oldBoundsNotifications = false
    private var oldFrameNotifications = false
    private var keyboardMonitor: Any?
    private var selecting = false
    private var documentSize = CGSize.zero
    #else
    private lazy var gestureMonitor = TranscriptGestureMonitor(owner: self)
    private var gestures: [UIGestureRecognizer] = []
    private var decelerationLayoutEpoch: UInt64?
    #endif

    init(rows: [AppleTranscriptRow], anchor: AppleTextScrollAnchor, label: String, identifier: String,
         observe: @escaping (AppleTextScrollAnchor) -> Void) {
        self.observe = observe; self.label = label; self.identifier = identifier
        update(rows: rows, published: anchor, label: label, identifier: identifier, observe: observe)
    }

    func update(rows next: [AppleTranscriptRow], published: AppleTextScrollAnchor, label: String, identifier: String,
                observe: @escaping (AppleTextScrollAnchor) -> Void) {
        self.observe = observe; self.label = label; self.identifier = identifier
        if let value = pending, value == published ||
            (!value.id.isEmpty && !next.contains(where: { $0.id == value.id })) { pending = nil }
        let desired = pending ?? published
        let changed = next != rows || desired != anchor
        rows = next; anchor = desired
        var start = 0
        spans = rows.map { row in
            let length = row.text.utf16.count
            defer { start += length + 1 }
            return Span(row: row, start: start, length: length)
        }
        content = rows.map(\.text).joined(separator: "\n")
        if changed { queueRestore() }
    }

    func connect(_ marker: TranscriptMarker) {
        guard active, marker.window != nil, marker.bounds.width > 0, marker.bounds.height > 0 else { return }
        var parent = marker.superview
        // Preserve the previously established editor while it still owns this
        // exact viewport; unrelated text controls cannot displace that link.
        var found = textView.flatMap { ownsViewport($0, marker: marker) ? $0 : nil }
        while found == nil, let view = parent {
            var matches: [TranscriptTextView] = []
            collect(view, marker: marker, into: &matches)
            if matches.count > 1 { marker.retryMount("Ambiguous native transcript attachment"); return }
            if let match = matches.first { found = match; break }
            parent = view.superview
        }
        guard let found else { marker.retryMount("Missing native SwiftUI transcript editor"); return }
        marker.mountMisses = 0; marker.lastMissGeneration = nil
        if found !== textView { attach(found) }
        found.isEditable = false
        found.isSelectable = true
        #if os(macOS)
        let scroll = found.enclosingScrollView!
        scroll.setAccessibilityIdentifier(identifier)
        scroll.setAccessibilityLabel(label)
        found.setAccessibilityLabel(label)
        #else
        found.accessibilityIdentifier = identifier
        found.accessibilityLabel = label
        #endif
        #if os(iOS)
        let current = found.gestureRecognizers ?? []
        if current != gestures {
            gestures.forEach { $0.removeTarget(gestureMonitor, action: #selector(TranscriptGestureMonitor.changed(_:))) }
            gestures = current
            gestures.forEach { $0.addTarget(gestureMonitor, action: #selector(TranscriptGestureMonitor.changed(_:))) }
        }
        #endif
        if needsRestore { queueRestore(layoutChanged: false) }
    }

    private func ownsViewport(_ text: TranscriptTextView, marker: TranscriptMarker) -> Bool {
        guard text.window === marker.window else { return false }
        let rect: CGRect
        #if os(macOS)
        // Selectable SwiftUI Text and the window's shared field editor can
        // inherit the OUTER layout scroll view. Neither owns its document.
        guard !text.isFieldEditor, !text.isHiddenOrHasHiddenAncestor,
              let scroll = text.enclosingScrollView, scroll.documentView === text else { return false }
        rect = scroll.convert(scroll.bounds, to: marker)
        #else
        guard !text.isHidden else { return false }
        rect = text.convert(text.bounds, to: marker)
        #endif
        // Compare viewport edges, not just a point inside an ancestor scroller.
        // One logical point permits the native backing-pixel rounding.
        let target = marker.bounds
        return abs(rect.minX - target.minX) <= 1 && abs(rect.minY - target.minY) <= 1 &&
            abs(rect.maxX - target.maxX) <= 1 && abs(rect.maxY - target.maxY) <= 1
    }

    private func collect(_ view: TranscriptMarkerBase, marker: TranscriptMarker,
                         into matches: inout [TranscriptTextView]) {
        #if os(macOS)
        guard !view.isHiddenOrHasHiddenAncestor else { return }
        #else
        guard !view.isHidden else { return }
        #endif
        if let text = view as? TranscriptTextView {
            if ownsViewport(text, marker: marker) { matches.append(text) }
            return
        }
        for child in view.subviews { collect(child, marker: marker, into: &matches) }
    }

    private func attach(_ view: TranscriptTextView) {
        removeObservers()
        textView = view
        view.isEditable = false; view.isSelectable = true
        #if os(macOS)
        guard let clip = view.enclosingScrollView?.contentView else {
            preconditionFailure("Missing native transcript clip view")
        }
        self.clip = clip; viewport = clip.bounds.size; documentSize = view.bounds.size
        lastPosition = clip.bounds.origin
        oldBoundsNotifications = clip.postsBoundsChangedNotifications
        oldFrameNotifications = view.postsFrameChangedNotifications
        clip.postsBoundsChangedNotifications = true; view.postsFrameChangedNotifications = true
        notifications.append(NotificationCenter.default.addObserver(
            forName: NSView.boundsDidChangeNotification, object: clip, queue: .main
        ) { [weak self] _ in self?.boundsChanged() })
        notifications.append(NotificationCenter.default.addObserver(
            forName: NSScrollView.didLiveScrollNotification, object: view.enclosingScrollView, queue: .main
        ) { [weak self] _ in self?.userInput() })
        notifications.append(NotificationCenter.default.addObserver(
            forName: NSScrollView.willStartLiveScrollNotification, object: view.enclosingScrollView, queue: .main
        ) { [weak self] _ in self?.userInput() })
        notifications.append(NotificationCenter.default.addObserver(
            forName: NSScrollView.didEndLiveScrollNotification, object: view.enclosingScrollView, queue: .main
        ) { [weak self] _ in self?.interactionEnded() })
        keyboardMonitor = NSEvent.addLocalMonitorForEvents(matching: [.keyDown, .leftMouseDown, .leftMouseDragged, .leftMouseUp]) {
            [weak self, weak view] event in
            guard let self, let view, event.window === view.window else { return event }
            if event.type == .keyDown, view.window?.firstResponder === view { self.userInput() }
            if event.type == .leftMouseDown {
                self.selecting = view.visibleRect.contains(view.convert(event.locationInWindow, from: nil))
                if self.selecting { self.userInput() }
            }
            if event.type == .leftMouseDragged, self.selecting { self.userInput() }
            if event.type == .leftMouseUp, self.selecting { self.selecting = false; self.interactionEnded() }
            return event
        }
        observations = [
            view.observe(\.textContainerInset, options: [.old, .new]) { [weak self] _, change in
                if change.oldValue != change.newValue { self?.queueRestore() }
            },
            view.observe(\.font, options: [.old, .new]) { [weak self] _, change in
                if change.oldValue != change.newValue { self?.queueRestore() }
            },
        ]
        notifications.append(NotificationCenter.default.addObserver(
            forName: NSView.frameDidChangeNotification, object: view, queue: .main
        ) { [weak self] _ in self?.documentChanged() })
        #else
        viewport = view.bounds.size; lastPosition = view.contentOffset
        observations = [
            view.observe(\.contentOffset, options: [.old, .new]) { [weak self] _, change in
                if change.oldValue != change.newValue { self?.nativeScrolled() }
            },
            view.observe(\.contentSize, options: [.old, .new]) { [weak self] _, change in
                // UIKit can refine text metrics during a native scroll. Changes
                // to rows, viewport, insets and font invalidate input separately.
                if change.oldValue != change.newValue { self?.queueRestore(layoutChanged: false) }
            },
            view.observe(\.bounds) { [weak self] _, _ in self?.boundsChanged() },
            view.observe(\.isDecelerating, options: [.new]) { [weak self] _, change in
                if change.newValue == false { self?.interactionEnded() }
            },
            view.observe(\.adjustedContentInset, options: [.old, .new]) { [weak self] _, change in
                if change.oldValue != change.newValue { self?.queueRestore() }
            },
            view.observe(\.textContainerInset, options: [.old, .new]) { [weak self] _, change in
                if change.oldValue != change.newValue { self?.queueRestore() }
            },
            view.observe(\.font, options: [.old, .new]) { [weak self] _, change in
                if change.oldValue != change.newValue { self?.queueRestore() }
            },
        ]
        #endif
        if let storage = view.textStorage as NSTextStorage? {
            notifications.append(NotificationCenter.default.addObserver(
                forName: NSTextStorage.didProcessEditingNotification, object: storage, queue: .main
            ) { [weak self] _ in
                guard let self, self.needsRestore else { return }
                self.queueRestore(layoutChanged: false)
            })
        }
        queueRestore()
    }

    private func boundsChanged() {
        #if os(macOS)
        guard let size = clip?.bounds.size else { return }
        #else
        guard let size = textView?.bounds.size else { return }
        #endif
        if size != viewport { viewport = size; queueRestore() }
        else { nativeScrolled() }
    }

    #if os(macOS)
    private func documentChanged() {
        guard let size = textView?.bounds.size, size != documentSize else { return }
        documentSize = size; queueRestore()
    }
    #endif

    private func nativeScrolled() {
        guard !applying, let position = nativePosition, position != lastPosition else { return }
        if acceptsInput { acceptMovement() }
        else { queueRestore(layoutChanged: false) }
    }

    private var tracking: Bool {
        #if os(macOS)
        // Live-scroll notifications authorize individual native events. Legacy
        // wheels need not pair willStart/didEnd, so they cannot own a latch.
        return selecting
        #else
        return textView.map { view in
            view.isTracking || view.isDragging || view.isDecelerating ||
                view.gestureRecognizers?.contains { $0.state == .began || $0.state == .changed } == true
        } ?? false
        #endif
    }

    private var nativePosition: CGPoint? {
        #if os(macOS)
        return clip?.bounds.origin
        #else
        return textView?.contentOffset
        #endif
    }

    private var acceptsInput: Bool {
        if inputLayoutEpoch == layoutEpoch { return true }
        #if os(iOS)
        if let view = textView {
            let pan = view.panGestureRecognizer.state
            if (pan == .began || pan == .changed) && lastInputLayoutEpoch == layoutEpoch { return true }
            if view.isDecelerating && decelerationLayoutEpoch == layoutEpoch { return true }
        }
        #endif
        return false
    }

    func userInput() {
        guard active, !applying else { return }
        inputEpoch &+= 1
        inputLayoutEpoch = layoutEpoch; lastInputLayoutEpoch = layoutEpoch
        let epoch = inputEpoch
        // A key, accessibility action or gesture event authorizes its dispatch
        // turn, not all future native geometry. Inertia is scoped separately.
        DispatchQueue.main.async { [weak self] in
            guard let self, self.active, self.inputEpoch == epoch else { return }
            self.flushObservation(); self.inputLayoutEpoch = nil
        }
        acceptMovement()
    }

    private func acceptMovement() {
        guard acceptsInput, readyView() != nil, let position = nativePosition, position != lastPosition else { return }
        restoreEpoch &+= 1; restoreQueued = false; needsRestore = false
        queueObservation()
    }

    func interactionEnded(decelerating: Bool = false) {
        #if os(iOS)
        if decelerating { decelerationLayoutEpoch = lastInputLayoutEpoch }
        #endif
        if lastInputLayoutEpoch == layoutEpoch {
            inputLayoutEpoch = layoutEpoch
            acceptMovement(); flushObservation(); inputLayoutEpoch = nil
        }
        if needsRestore && !tracking { queueRestore(layoutChanged: false) }
    }

    private func queueRestore(layoutChanged: Bool = true) {
        guard active, !applying else { return }
        if layoutChanged { layoutEpoch &+= 1; inputLayoutEpoch = nil; observationQueued = false }
        needsRestore = true
        guard !tracking, !restoreQueued else { return }
        restoreQueued = true
        restoreEpoch &+= 1
        let epoch = restoreEpoch
        DispatchQueue.main.async { [weak self] in
            guard let self, self.active, self.restoreQueued, self.restoreEpoch == epoch else { return }
            self.restoreQueued = false
            guard !self.tracking else { return }
            self.restore()
        }
    }

    private func queueObservation() {
        guard active, acceptsInput, !applying, !restoreQueued, !observationQueued else { return }
        observationQueued = true
        DispatchQueue.main.async { [weak self] in self?.flushObservation() }
    }

    func flushObservation() {
        guard active, observationQueued, acceptsInput, !applying, !restoreQueued else { return }
        observationQueued = false
        capture()
    }

    func accessibilityScroll(_ edge: Edge) {
        guard let view = readyView() else { return }
        userInput()
        #if os(macOS)
        guard let clip else { return }
        var point = clip.bounds.origin
        switch edge {
        case .top: point.y += view.isFlipped ? -clip.bounds.height : clip.bounds.height
        case .bottom: point.y += view.isFlipped ? clip.bounds.height : -clip.bounds.height
        case .leading: point.x -= clip.bounds.width
        case .trailing: point.x += clip.bounds.width
        }
        let bounds = clip.constrainBoundsRect(CGRect(origin: point, size: clip.bounds.size))
        clip.scroll(to: bounds.origin); view.enclosingScrollView?.reflectScrolledClipView(clip)
        #else
        var point = view.contentOffset
        switch edge {
        case .top: point.y -= view.bounds.height
        case .bottom: point.y += view.bounds.height
        case .leading: point.x -= view.bounds.width
        case .trailing: point.x += view.bounds.width
        }
        point.x = max(-view.adjustedContentInset.left,
            min(point.x, max(-view.adjustedContentInset.left,
                view.contentSize.width - view.bounds.width + view.adjustedContentInset.right)))
        point.y = max(-view.adjustedContentInset.top,
            min(point.y, max(-view.adjustedContentInset.top,
                view.contentSize.height - view.bounds.height + view.adjustedContentInset.bottom)))
        view.setContentOffset(point, animated: false)
        UIAccessibility.post(notification: .pageScrolled, argument: nil)
        #endif
        flushObservation()
    }

    private func readyView() -> TranscriptTextView? {
        guard let view = textView, view.window != nil, !spans.isEmpty,
              viewport.width > 0, viewport.height > 0 else { return nil }
        #if os(macOS)
        guard view.string == content else { return nil }
        #else
        guard view.text == content else { return nil }
        #endif
        return view
    }

    private func utf16Position() -> Int? {
        guard !anchor.id.isEmpty, let span = spans.first(where: { $0.row.id == anchor.id }) else { return nil }
        let bytes = span.row.text.utf8.prefix(Int(anchor.utf8Offset))
        // A valid scalar boundary can lie inside an extended grapheme cluster.
        guard let prefix = String(bytes: bytes, encoding: .utf8) else {
            preconditionFailure("Invalid published transcript UTF-8 offset")
        }
        return span.start + prefix.utf16.count
    }

    private func capturedAnchor(_ position: Int) -> AppleTextScrollAnchor? {
        guard let span = spans.last(where: { $0.start <= position }), !span.row.id.isEmpty else { return nil }
        var offset = min(max(0, position - span.start), span.length)
        let utf16 = span.row.text.utf16
        if offset > 0, offset < utf16.count,
           (0xdc00...0xdfff).contains(utf16[utf16.index(utf16.startIndex, offsetBy: offset)]) { offset -= 1 }
        let prefix = String(decoding: utf16.prefix(offset), as: UTF16.self)
        return AppleTextScrollAnchor(id: span.row.id, utf8Offset: UInt32(clamping: prefix.utf8.count))
    }

    private func capture() {
        guard let view = readyView(), nativePosition != lastPosition else { return }
        let next: AppleTextScrollAnchor?
        #if os(macOS)
        guard let clip else { return }
        let visible = view.visibleRect
        let limit = clip.constrainBoundsRect(CGRect(x: clip.bounds.minX,
            y: view.isFlipped ? view.bounds.maxY : view.bounds.minY,
            width: clip.bounds.width, height: clip.bounds.height))
        if view.isFlipped ? clip.bounds.minY >= limit.minY - 1 : clip.bounds.minY <= limit.minY + 1 {
            next = AppleTextScrollAnchor(id: "", utf8Offset: 0)
        } else {
            let point = CGPoint(x: max(visible.minX, view.textContainerOrigin.x) + 1,
                y: view.isFlipped ? visible.minY + 1 : visible.maxY - 1)
            let index = view.characterIndexForInsertion(at: point)
            next = index == NSNotFound ? nil : capturedAnchor(index)
        }
        #else
        let end = max(-view.adjustedContentInset.top,
            view.contentSize.height - view.bounds.height + view.adjustedContentInset.bottom)
        if view.contentOffset.y >= end - 1 {
            next = AppleTextScrollAnchor(id: "", utf8Offset: 0)
        } else if let at = view.closestPosition(to: CGPoint(
            x: view.contentOffset.x + view.adjustedContentInset.left + view.textContainerInset.left + 1,
            y: view.contentOffset.y + view.adjustedContentInset.top + 1)) {
            next = capturedAnchor(view.offset(from: view.beginningOfDocument, to: at))
        } else { next = nil }
        #endif
        lastPosition = nativePosition
        guard let next, next != anchor else { return }
        pending = next; anchor = next
        observe(next)
    }

    private func restore() {
        guard let view = readyView() else { return }
        needsRestore = false
        applying = true
        defer { lastPosition = nativePosition; applying = false }
        view.isEditable = false; view.isSelectable = true
        let position = utf16Position()
        #if os(macOS)
        guard let clip, let window = view.window else { return }
        var y = view.isFlipped ? view.bounds.maxY : view.bounds.minY
        if let position {
            let range = NSRange(location: position, length: 0)
            // NSTextInputClient screen rectangles can reflect the currently
            // visible area for an offscreen range. Realize the exact character
            // before aligning its visual line; this does not change selection.
            view.layoutSubtreeIfNeeded()
            view.scrollRangeToVisible(range)
            var actual = NSRange()
            let rect = view.firstRect(forCharacterRange: range, actualRange: &actual)
            guard rect.origin.x.isFinite, rect.origin.y.isFinite,
                  rect.width.isFinite, rect.height.isFinite, rect.height > 0 else {
                // Keep the request until a later real layout/update supplies
                // native metrics; an unavailable rect is not document origin.
                needsRestore = true
                return
            }
            let local = view.convert(window.convertFromScreen(rect), from: nil)
            y = view.isFlipped ? local.minY : local.maxY - clip.bounds.height
        }
        let bounds = clip.constrainBoundsRect(CGRect(x: clip.bounds.minX, y: y,
            width: clip.bounds.width, height: clip.bounds.height))
        clip.scroll(to: bounds.origin)
        view.enclosingScrollView?.reflectScrolledClipView(clip)
        #else
        view.layoutIfNeeded()
        var y = view.contentSize.height - view.bounds.height + view.adjustedContentInset.bottom
        if let position, let at = view.position(from: view.beginningOfDocument, offset: position) {
            y = view.caretRect(for: at).minY - view.adjustedContentInset.top
        }
        y = max(-view.adjustedContentInset.top,
            min(y, max(-view.adjustedContentInset.top,
                view.contentSize.height - view.bounds.height + view.adjustedContentInset.bottom)))
        view.setContentOffset(CGPoint(x: view.contentOffset.x, y: y), animated: false)
        #endif
    }

    private func removeObservers() {
        notifications.forEach(NotificationCenter.default.removeObserver); notifications.removeAll()
        #if os(macOS)
        clip?.postsBoundsChangedNotifications = oldBoundsNotifications
        textView?.postsFrameChangedNotifications = oldFrameNotifications
        clip = nil
        if let keyboardMonitor { NSEvent.removeMonitor(keyboardMonitor); self.keyboardMonitor = nil }
        selecting = false
        #endif
        observations.forEach { $0.invalidate() }; observations.removeAll()
        #if os(iOS)
        gestures.forEach { $0.removeTarget(gestureMonitor, action: #selector(TranscriptGestureMonitor.changed(_:))) }
        gestures.removeAll()
        #endif
        textView = nil; lastPosition = nil
    }

    func unmount() { flushObservation(); active = false; removeObservers() }
    deinit { removeObservers() }
}

#if os(iOS)
private final class TranscriptGestureMonitor: NSObject {
    private weak var owner: TranscriptCoordinator?
    private var activeGestures: Set<ObjectIdentifier> = []
    init(owner: TranscriptCoordinator) { self.owner = owner }
    @objc func changed(_ recognizer: UIGestureRecognizer) {
        switch recognizer.state {
        case .began, .changed:
            activeGestures.insert(ObjectIdentifier(recognizer)); owner?.userInput()
        case .ended, .cancelled, .failed:
            guard activeGestures.remove(ObjectIdentifier(recognizer)) != nil else { return }
            let panEnded = recognizer.state == .ended &&
                recognizer === recognizer.view.flatMap { ($0 as? UITextView)?.panGestureRecognizer }
            owner?.interactionEnded(decelerating: panEnded)
        default: break
        }
    }
}
#endif

private final class TranscriptMarker: TranscriptMarkerBase {
    weak var coordinator: TranscriptCoordinator?
    var mountMisses = 0
    var lastMissGeneration: UInt64?
    private var layoutGeneration: UInt64 = 0
    private var connectQueued = false
    init(coordinator: TranscriptCoordinator) {
        self.coordinator = coordinator
        super.init(frame: .zero)
        #if os(iOS)
        isAccessibilityElement = false
        #endif
    }
    required init?(coder: NSCoder) { fatalError("Transcript attachments are not decoded") }
    func retryMount(_ message: String) {
        guard lastMissGeneration != layoutGeneration else { return }
        lastMissGeneration = layoutGeneration
        mountMisses += 1
        precondition(mountMisses <= 2, message)
        #if os(macOS)
        needsLayout = true
        #else
        setNeedsLayout()
        #endif
    }
    func connectAfterLayout() {
        guard !connectQueued else { return }
        connectQueued = true
        DispatchQueue.main.async { [weak self] in
            guard let self else { return }
            self.connectQueued = false
            self.coordinator?.connect(self)
        }
    }
    #if os(macOS)
    override func hitTest(_ point: NSPoint) -> NSView? { nil }
    override func viewWillMove(toWindow newWindow: NSWindow?) {
        if newWindow == nil { coordinator?.flushObservation() }; super.viewWillMove(toWindow: newWindow)
    }
    override func viewDidMoveToWindow() { super.viewDidMoveToWindow(); connectAfterLayout() }
    override func layout() { super.layout(); layoutGeneration &+= 1; connectAfterLayout() }
    #else
    override func hitTest(_ point: CGPoint, with event: UIEvent?) -> UIView? { nil }
    override func willMove(toWindow newWindow: UIWindow?) {
        if newWindow == nil { coordinator?.flushObservation() }; super.willMove(toWindow: newWindow)
    }
    override func didMoveToWindow() { super.didMoveToWindow(); connectAfterLayout() }
    override func layoutSubviews() { super.layoutSubviews(); layoutGeneration &+= 1; connectAfterLayout() }
    #endif
}

#if os(macOS)
private struct TranscriptAttachment: NSViewRepresentable {
    let rows: [AppleTranscriptRow]
    let anchor: AppleTextScrollAnchor
    let label: String
    let identifier: String
    let handle: AppleTranscriptScrollHandle
    let observe: (AppleTextScrollAnchor) -> Void
    func makeCoordinator() -> TranscriptCoordinator {
        let value = TranscriptCoordinator(rows: rows, anchor: anchor, label: label, identifier: identifier, observe: observe)
        handle.bind(value); return value
    }
    func makeNSView(context: Context) -> TranscriptMarker { TranscriptMarker(coordinator: context.coordinator) }
    func updateNSView(_ view: TranscriptMarker, context: Context) {
        context.coordinator.update(rows: rows, published: anchor, label: label, identifier: identifier, observe: observe); view.connectAfterLayout()
    }
    static func dismantleNSView(_ view: TranscriptMarker, coordinator: TranscriptCoordinator) { coordinator.unmount() }
}
#else
private struct TranscriptAttachment: UIViewRepresentable {
    let rows: [AppleTranscriptRow]
    let anchor: AppleTextScrollAnchor
    let label: String
    let identifier: String
    let handle: AppleTranscriptScrollHandle
    let observe: (AppleTextScrollAnchor) -> Void
    func makeCoordinator() -> TranscriptCoordinator {
        let value = TranscriptCoordinator(rows: rows, anchor: anchor, label: label, identifier: identifier, observe: observe)
        handle.bind(value); return value
    }
    func makeUIView(context: Context) -> TranscriptMarker { TranscriptMarker(coordinator: context.coordinator) }
    func updateUIView(_ view: TranscriptMarker, context: Context) {
        context.coordinator.update(rows: rows, published: anchor, label: label, identifier: identifier, observe: observe); view.connectAfterLayout()
    }
    static func dismantleUIView(_ view: TranscriptMarker, coordinator: TranscriptCoordinator) { coordinator.unmount() }
}
#endif
