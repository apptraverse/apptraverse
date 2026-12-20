import AppKit
import AppTraverseCalendarMac
import Foundation
import SwiftUI
@testable import AppTraverseMacUI

private struct SavedProjection: Codable {
    let mainFrame: CGRect
    let widgetTopLeft: CGPoint
    let rows: [String]
    let lastSync: Int64
    let topRow: Int?
}

private struct SavedReorderProjection: Codable {
    let rows: [String]
    let lastSync: Int64
    let anchor: String
    let nativeOffset: CGFloat
}

@MainActor
private final class CalendarAcceptance {
    private enum Phase: String {
        case seed, recover, reorder
        case reorderSeed = "reorder-seed"
    }

    let desktop: CalendarMacDesktop
    private let root: URL
    private let phase: Phase

    private var profile: URL { root.appendingPathComponent("profile", isDirectory: true) }
    private var saved: URL { root.appendingPathComponent("seed.json") }
    private var offlineMarker: URL { root.appendingPathComponent("offline.marker") }
    private var reorderSeed: URL { root.appendingPathComponent("reorder-seed.json") }

    init(root: URL, phase: String) {
        guard let phase = Phase(rawValue: phase) else {
            preconditionFailure("Invalid Calendar fixture phase")
        }
        self.root = root
        self.phase = phase
        self.desktop = CalendarMacDesktop(
            profileDirectory: root.appendingPathComponent("profile", isDirectory: true).path)
    }

    func run() async {
        desktop.host.sessionDidFinish = { [self] status in
            precondition(status == 0, "Calendar shutdown failed")
            for path in ["user.bin", "local/user.bin"] {
                let data = try! Data(contentsOf: profile.appendingPathComponent(path))
                precondition(!data.isEmpty, "Native Calendar profile is missing \(path)")
            }
            print("PASS: Calendar shutdown persisted separate USER and LOCAL")
            fflush(stdout)
            exit(status)
        }
        await wait("Calendar restores its SwiftUI window projection") { [self] in
            guard let state = desktop.state else { return false }
            let main = desktop.host.windows[state.mainToken]
            let widget = desktop.host.windows[state.widgetToken]
            guard state.mainToken != state.widgetToken, main?.clientSize != nil, widget != nil,
                  desktop.host.nativeWindow(for: state.mainToken) != nil else { return false }
            if phase == .recover { return true }
            return widget?.clientSize != nil && desktop.host.nativeWindow(for: state.widgetToken) != nil
        }
        await wait("the main window hosts all pickers and the widget contains only clock and meeting text") { [self] in
            guard let state = desktop.state, let main = desktop.host.windows[state.mainToken],
                  let widget = desktop.host.windows[state.widgetToken] else { return false }
            let pickerIDs = Set(state.choices.map(\.identity))
            let widgetControls = Set(widget.pendingCustom.values.map(\.controlID))
            return state.choices.count == 4 && state.choices.allSatisfy { $0.parent == state.mainToken } &&
                pickerIDs.isSubset(of: main.pendingCustom.keys) &&
                widgetControls == Set([state.clockControl, state.meetingControl])
        }
        switch phase {
        case .seed: await seed()
        case .recover: await verifyRecovery()
        case .reorderSeed, .reorder:
            if phase == .reorderSeed { await seedSameLabelReorder() }
            else { await verifySameLabelReorder() }
            desktop.host.requestStop()
            return
        }
        let quit = Self.quitMenuItem
        precondition(quit?.title == "Выйти из календаря", "The application menu must reflect the current Calendar language")
        precondition(quit?.action.map { NSApp.sendAction($0, to: quit?.target, from: quit) } == true,
                     "The native Cmd+Q menu item must shut down Calendar")
    }

    private func seed() async {
        await wait("initial provider snapshot appears in the main list and next-meeting widget") { [self] in
            guard let state = desktop.state else { return false }
            return state.meetingCount == 24 && state.lastSync > 0 &&
                state.rows.contains { $0.title.contains("Focus day") } &&
                state.nextMeetingText.contains("Team sync") && desktop.statusMenuTitle == "Google Calendar"
        }
        let state = desktop.state!
        let main = desktop.host.nativeWindow(for: state.mainToken)!
        let widget = desktop.host.nativeWindow(for: state.widgetToken)!
        let host = desktop.host
        let clock = state.clockText
        await wait("the native Refresh button reflects the connected model projection") { [self] in
            guard let state = desktop.state,
                  let refresh = host.windows[state.mainToken]?.buttons.first(where: { $0.title == "Refresh" }) else {
                return false
            }
            return state.refreshEnabled && refresh.enabled == state.refreshEnabled
        }
        await wait("widget clock updates on the model timer") { [self] in
            guard let text = desktop.state?.clockText else { return false }
            return !clock.isEmpty && text != clock
        }

        await wait("the English application menu exposes Calendar on Cmd+Q") {
            Self.quitMenuItem?.title == "Quit Calendar"
        }

        // These command numbers are the common CalendarSetting values.
        desktop.selectSetting(0, value: 1)  // Language
        desktop.selectSetting(1, value: 3)  // Soft dark
        desktop.selectSetting(5, value: 1)  // Widget horizon
        desktop.selectSetting(6, value: 3)  // Main period
        desktop.selectSetting(2, value: 1)  // Pin widget
        await wait("published settings reach the native widget and the shared window host") { [self] in
            guard let state = desktop.state else { return false }
            return state.language == 1 && state.theme == 3 && state.horizon == 1 &&
                state.period == 3 && state.pinned && widget.level == .floating &&
                host.windows[state.mainToken]?.softenDark == true
        }
        let workArea = main.screen!.visibleFrame
        let mainSize = CGSize(width: floor(workArea.width * 0.51),
                              height: min(500, floor(workArea.height * 0.62)))
        let mainFrame = CGRect(origin: CGPoint(x: workArea.minX + 48, y: workArea.minY + 46),
                               size: mainSize)
        move(main, token: state.mainToken, to: mainFrame)
        let widgetArea = widget.screen!.visibleFrame
        var widgetFrame = widget.frame
        widgetFrame.origin = CGPoint(x: widgetArea.maxX - widgetFrame.width - 26,
                                    y: widgetArea.maxY - widgetFrame.height - 74)
        move(widget, token: state.widgetToken, to: widgetFrame)
        await wait("both native windows accept their respective test placement") {
            Self.same(main.frame, mainFrame) && Self.same(Self.topLeft(widget.frame), Self.topLeft(widgetFrame))
        }
        await verifyWidgetContentFit(in: widget, main: main)
        await wait("the Calendar menu bar title and native Cmd+Q follow the Russian language selection") { [self] in
            desktop.statusMenuTitle == "Календарь Google" &&
                Self.quitMenuItem?.title == "Выйти из календаря"
        }
        await verifyScrollThroughRowReplacement(in: main)

        desktop.windowAction(3)  // HideWidget
        await wait("model hiding orders the widget out and retains its native window") { [self] in
            desktop.state?.widgetVisible == false && !widget.isVisible &&
                host.nativeWindow(for: state.widgetToken) === widget
        }
        let published = desktop.state!
        let projection = SavedProjection(mainFrame: main.frame, widgetTopLeft: Self.topLeft(widget.frame),
                                         rows: published.rows.map(\.title), lastSync: published.lastSync,
                                         topRow: published.topRow)
        try! JSONEncoder().encode(projection).write(to: saved, options: .atomic)
    }

    private func verifyRecovery() async {
        let savedProjection = try! JSONDecoder().decode(SavedProjection.self, from: Data(contentsOf: saved))
        await wait("cold offline launch renders the saved USER snapshot and freshness") { [self] in
            guard let state = desktop.state else { return false }
            return state.status == 5 && state.lastSync == savedProjection.lastSync &&
                state.statusText.contains("Синхр.") &&
                state.rows.map(\.title) == savedProjection.rows
        }
        let state = desktop.state!
        let host = desktop.host
        let main = host.nativeWindow(for: state.mainToken)!
        await wait("the same startup restores LOCAL preferences, main placement and widget visibility") { [self] in
            guard let state = desktop.state else { return false }
            return state.language == 1 && state.theme == 3 && state.horizon == 1 &&
                state.period == 3 && state.pinned && state.mainVisible && main.isVisible &&
                !state.widgetVisible && host.nativeWindow(for: state.widgetToken)?.isVisible != true &&
                Self.same(main.frame, savedProjection.mainFrame)
        }
        if let topRow = savedProjection.topRow {
            precondition(topRow > 0, "Calendar seed must save a scrolled meeting list")
            await wait("cold restore restores the saved top row and scrolls the native meeting list") { [self] in
                desktop.state?.topRow == topRow && Self.meetingScrollView(in: main).map(Self.scrolledFromTop) == true
            }
        }
        desktop.windowAction(2)  // ToggleWidget
        await wait("showing the restored widget retains its pin and LOCAL position while offline") { [self] in
            guard let widget = host.nativeWindow(for: state.widgetToken) else { return false }
            return desktop.state?.widgetVisible == true && widget.isVisible && widget.level == .floating &&
                Self.same(Self.topLeft(widget.frame), savedProjection.widgetTopLeft)
        }
        let clock = desktop.state!.clockText
        await wait("the offline clock continues without a provider response") { [self] in
            desktop.state?.clockText != clock
        }
        try! FileManager.default.removeItem(at: offlineMarker)
        await wait("the native Refresh button reflects the offline model projection") { [self] in
            guard let state = desktop.state,
                  let refresh = host.windows[state.mainToken]?.buttons.first(where: { $0.title == "Обновить" }) else {
                return false
            }
            return state.status == 5 && state.refreshEnabled && refresh.enabled == state.refreshEnabled
        }
        let refresh = host.windows[state.mainToken]!.buttons.first { $0.title == "Обновить" }!
        refresh.click()
        await wait("Refresh replaces offline USER with the resumed provider snapshot") { [self] in
            guard let state = desktop.state else { return false }
            return state.status == 3 && state.lastSync >= savedProjection.lastSync &&
                state.rows.contains { $0.title.contains("Focus day after reconnect") }
        }

        let token = state.widgetToken
        host.nativeWindow(for: token)!.performClose(nil)
        await wait("closing the native widget hides its logical window") { [self] in
            desktop.state?.widgetVisible == false && desktop.state?.widgetToken == token &&
                host.nativeWindow(for: token)?.isVisible != true
        }
        desktop.windowAction(2)  // ToggleWidget
        await wait("reopening a title-bar-closed widget preserves its identity and pin") { [self] in
            guard let window = host.nativeWindow(for: token) else { return false }
            return desktop.state?.widgetVisible == true && desktop.state?.widgetToken == token &&
                window.isVisible && window.level == .floating
        }
    }

    private func verifyWidgetContentFit(in widget: NSWindow, main: NSWindow) async {
        let mainFrame = main.frame
        let widgetAnchor = Self.topLeft(widget.frame)
        let host = desktop.host
        let state = desktop.state!
        func button(_ title: String) -> MacButtonAdapter? {
            host.windows[state.mainToken]?.buttons.first { $0.title == title && $0.enabled }
        }
        func windowsRetainPlacement() -> Bool {
            Self.same(main.frame, mainFrame) && Self.same(Self.topLeft(widget.frame), widgetAnchor)
        }
        func containsScrollView(_ view: NSView) -> Bool {
            view is NSScrollView || view.subviews.contains(where: containsScrollView)
        }
        func widgetContentFits() -> Bool {
            guard let view = widget.contentView, !containsScrollView(view),
                  let measured = host.windows[state.widgetToken]?.fittedContentSize else { return false }
            let viewport = widget.contentLayoutRect
            return viewport.width + 1 >= measured.width && viewport.height + 1 >= measured.height
        }

        await wait("the long meeting title fits in a wrapped widget without a scroll view") { [self] in
            desktop.state?.nextMeetingText.hasSuffix("End of meeting title.") == true &&
                widget.frame.height > 160 && widgetContentFits() && windowsRetainPlacement() &&
                button("Отключить") != nil
        }
        let expanded = widget.frame
        button("Отключить")!.click()
        await wait("the disconnected widget contracts at the same position") { [self] in
            desktop.state?.meetingCount == 0 && expanded.height - widget.frame.height > 24 &&
                widgetContentFits() && windowsRetainPlacement() && button("Подключить") != nil
        }
        let compact = widget.frame
        button("Подключить")!.click()
        await wait("the restored long title expands the widget without moving either window") { [self] in
            desktop.state?.meetingCount == 24 &&
                desktop.state?.nextMeetingText.hasSuffix("End of meeting title.") == true &&
                widget.frame.height - compact.height > 24 && Self.same(widget.frame, expanded) &&
                widgetContentFits() && windowsRetainPlacement()
        }
        print("PASS: Calendar widget native frames, expanded \(expanded), compact \(compact)")
    }

    private func seedSameLabelReorder() async {
        let host = desktop.host
        await wait("the provider publishes the two identical meeting labels") { [self] in
            guard let state = desktop.state, state.status == 3, state.lastSync > 0,
                  state.rows.count == 24 else { return false }
            let labels = state.rows.map(\.title)
            return labels[3].contains("Parallel meeting") && labels[3] == labels[4] &&
                labels[2] != labels[3] && labels[4] != labels[5]
        }
        let token = desktop.state!.mainToken
        let main = host.nativeWindow(for: token)!
        let workArea = main.screen!.visibleFrame
        let frame = CGRect(x: workArea.minX + 48, y: workArea.minY + 46,
                           width: floor(workArea.width * 0.51),
                           height: min(500, floor(workArea.height * 0.62)))
        move(main, token: token, to: frame)
        await wait("the same-label list has a native scrollable viewport at the test size") {
            guard let viewport = host.windows[token]?.clientSize else { return false }
            return Self.same(main.frame, frame) && abs(viewport.width - main.contentLayoutRect.width) <= 2 &&
                Self.meetingScrollView(in: main) != nil
        }

        let scroll = Self.meetingScrollView(in: main)!
        let clip = scroll.contentView
        let rowHeight = clip.documentRect.height / CGFloat(desktop.state!.rows.count)
        let initialOffset = Self.scrollOffset(scroll)
        let candidates = Self.nestedMeetingScrollCandidates(in: main).map {
            "\(ObjectIdentifier($0)) clip=\($0.contentView.bounds) excess=\(Self.excessHeight($0))"
        }
        print("Calendar reorder selected \(ObjectIdentifier(scroll)) from nested scroll candidates \(candidates)")
        fflush(stdout)
        // Land inside row 4 so the top visible occurrence is stable across display scales.
        Self.scrollByWheel(scroll, distance: 4.25 * rowHeight - initialOffset)
        await wait("the wheel moves the selected native viewport") {
            Self.meetingScrollView(in: main) === scroll && scroll.contentView === clip &&
                Self.scrollOffset(scroll) - initialOffset > 5
        }
        await wait("the model publishes the wheel's nonzero Calendar anchor") { [self] in
            (desktop.state?.topRow ?? 0) > 0
        }
        let firstTop = desktop.state!.topRow
        if firstTop != 4 {
            Self.scrollByWheel(scroll, distance: CGFloat(4 - firstTop) * rowHeight)
        }
        await wait("the model anchors row 4 in the native viewport") { [self] in
            guard let state = desktop.state else { return false }
            return state.topRow == 4 && state.topMeeting.hasPrefix("same-label-4@") &&
                Self.meetingScrollView(in: main) === scroll && Self.scrolledFromTop(scroll)
        }
        let state = desktop.state!
        let seed = SavedReorderProjection(rows: state.rows.map(\.title), lastSync: state.lastSync,
                                          anchor: state.topMeeting, nativeOffset: Self.scrollOffset(scroll))
        try! JSONEncoder().encode(seed).write(to: reorderSeed, options: .atomic)
        print("Calendar reorder stored anchor \(seed.anchor) at native offset \(seed.nativeOffset)")
        fflush(stdout)
    }

    private func verifySameLabelReorder() async {
        let seed = try! JSONDecoder().decode(SavedReorderProjection.self, from: Data(contentsOf: reorderSeed))
        let host = desktop.host
        await wait("cold offline Calendar restores the stored USER rows and row 4 in the native viewport") { [self] in
            guard let state = desktop.state, state.status == 5, state.lastSync == seed.lastSync,
                  state.topRow == 4, state.topMeeting == seed.anchor, state.rows.map(\.title) == seed.rows,
                  let main = host.nativeWindow(for: state.mainToken),
                  let scroll = Self.meetingScrollView(in: main) else { return false }
            let rowHeight = scroll.contentView.documentRect.height / CGFloat(state.rows.count)
            let offset = Self.scrollOffset(scroll)
            return offset > 5 && abs(offset - seed.nativeOffset) <= rowHeight / 2
        }

        let before = desktop.state!
        let token = before.mainToken
        let main = host.nativeWindow(for: token)!
        let scroll = Self.meetingScrollView(in: main)!
        let clip = scroll.contentView
        let beforeOffset = Self.scrollOffset(scroll)
        let originalIDs = before.rows.map(\.identity)
        print("Calendar reorder restored anchor \(seed.anchor), seed offset \(seed.nativeOffset), " +
              "cold native offset \(beforeOffset)")
        fflush(stdout)
        await wait("the native Refresh button is enabled while offline") { [self] in
            desktop.state?.status == 5 && host.windows[token]?.buttons.first { $0.title == "Refresh" }?.enabled == true
        }
        try! FileManager.default.removeItem(at: offlineMarker)
        host.windows[token]!.buttons.first { $0.title == "Refresh" }!.click()

        await wait("Refresh moves the same occurrence from row 4 to row 3 while labels stay equal",
                   timeout: .seconds(120)) { [self] in
            guard let current = desktop.state else { return false }
            return current.status == 3 && current.topRow == 3 && current.topMeeting == seed.anchor &&
                current.rows.map(\.title) == seed.rows
        }
        print("Calendar reorder model top 4 to 3, " +
              "native offsets \(beforeOffset) to \(Self.scrollOffset(scroll)) after publication")
        fflush(stdout)
        await wait("the same native viewport follows the exact occurrence one row up") { [self] in
            guard let current = desktop.state else { return false }
            precondition(current.rows.map(\.identity) == originalIDs,
                         "Same-label reorder must retain the projected row identities")
            return current.topRow == 3 && current.topMeeting == seed.anchor &&
                Self.meetingScrollView(in: main) === scroll && scroll.contentView === clip &&
                beforeOffset - Self.scrollOffset(scroll) > 5
        }
        print("Calendar reorder verified offsets \(beforeOffset) to \(Self.scrollOffset(scroll))")
        fflush(stdout)
    }

    private func verifyScrollThroughRowReplacement(in main: NSWindow) async {
        await wait("the native meeting list has scrollable content at the current window size") { [self] in
            guard let state = desktop.state, let viewport = desktop.host.windows[state.mainToken]?.clientSize else {
                return false
            }
            return abs(viewport.width - main.contentLayoutRect.width) <= 2 && Self.meetingScrollView(in: main) != nil
        }
        let scroll = Self.meetingScrollView(in: main)!
        Self.scrollByWheel(scroll)
        await wait("the native meeting viewport moves after a scroll-wheel event") {
            Self.meetingScrollView(in: main).map(Self.scrolledFromTop) == true
        }
        await wait("native scrolling publishes a nonzero top row") { [self] in
            (desktop.state?.topRow ?? 0) > 0 && Self.scrolledFromTop(scroll)
        }
        let topRow = desktop.state!.topRow
        var identities = desktop.state!.rows.map(\.identity)
        for language in [0, 1] {
            desktop.selectSetting(0, value: language)
            await wait("replacing meeting rows for language \(language) retains the native scroll position") { [self] in
                guard let state = desktop.state, let scroll = Self.meetingScrollView(in: main) else { return false }
                return state.language == language && state.rows.map(\.identity) != identities &&
                    state.topRow == topRow && Self.scrolledFromTop(scroll)
            }
            identities = desktop.state!.rows.map(\.identity)
        }
    }

    private static var quitMenuItem: NSMenuItem? {
        let items = NSApp.mainMenu?.items.first?.submenu?.items.filter {
            $0.keyEquivalent == "q" &&
                $0.keyEquivalentModifierMask.intersection(.deviceIndependentFlagsMask) == .command
        }
        return items?.count == 1 ? items?.first : nil
    }

    private static func meetingScrollView(in window: NSWindow) -> NSScrollView? {
        nestedMeetingScrollCandidates(in: window).max { excessHeight($0) < excessHeight($1) }
    }

    private static func nestedMeetingScrollCandidates(in window: NSWindow) -> [NSScrollView] {
        func collect(_ view: NSView, insideScrollView: Bool) -> [NSScrollView] {
            let scroll = view as? NSScrollView
            let children = view.subviews.flatMap { collect($0, insideScrollView: insideScrollView || scroll != nil) }
            guard insideScrollView, let scroll, scroll.documentView != nil, excessHeight(scroll) > 24 else {
                return children
            }
            return children + [scroll]
        }
        return window.contentView.map { collect($0, insideScrollView: false) } ?? []
    }

    private static func excessHeight(_ scroll: NSScrollView) -> CGFloat {
        scroll.contentView.documentRect.height - scroll.contentView.bounds.height
    }

    private static func scrollByWheel(_ scroll: NSScrollView, distance: CGFloat? = nil) {
        let offset = distance ?? min(scroll.contentView.bounds.height * 0.45, excessHeight(scroll) * 0.5)
        let scrollEvent = CGEvent(scrollWheelEvent2Source: nil, units: .pixel, wheelCount: 1,
                                  wheel1: -Int32(offset.rounded()), wheel2: 0, wheel3: 0)!
        scroll.scrollWheel(with: NSEvent(cgEvent: scrollEvent)!)
    }

    private static func scrolledFromTop(_ scroll: NSScrollView) -> Bool {
        scrollOffset(scroll) > 1
    }

    private static func scrollOffset(_ scroll: NSScrollView) -> CGFloat {
        let clip = scroll.contentView
        return clip.isFlipped ? clip.bounds.minY - clip.documentRect.minY :
            clip.documentRect.maxY - clip.bounds.maxY
    }

    private func move(_ window: NSWindow, token: UInt64, to frame: CGRect) {
        let host = desktop.host
        let scene = host.windows[token]!.sceneID
        host.nativeWindowWillMove(scene, window)
        window.setFrame(frame, display: true)
        host.nativeWindowInteractionFinished(scene, window, commit: true)
    }

    private static func topLeft(_ frame: CGRect) -> CGPoint {
        CGPoint(x: frame.minX, y: frame.maxY)
    }

    private static func same(_ first: CGPoint, _ second: CGPoint) -> Bool {
        abs(first.x - second.x) <= 2 && abs(first.y - second.y) <= 2
    }

    private static func same(_ first: CGRect, _ second: CGRect) -> Bool {
        same(topLeft(first), topLeft(second)) &&
            abs(first.width - second.width) <= 2 && abs(first.height - second.height) <= 2
    }

    private func wait(_ step: String, timeout: Duration = .seconds(75), until ready: () -> Bool) async {
        // The Debug model compacts its journals on the model thread before publishing.
        let deadline = ContinuousClock.now + timeout
        while !ready() {
            guard ContinuousClock.now < deadline else {
                let state = desktop.state
                let windows = desktop.host.windows.values.map { ($0.title, String(describing:
                    desktop.host.nativeWindow(for: $0.id)?.frame)) }
                let settings = state.map { [$0.language, $0.theme, $0.horizon, $0.period, $0.pinned ? 1 : 0] }
                let scroll = state.flatMap { desktop.host.nativeWindow(for: $0.mainToken) }
                    .flatMap(Self.meetingScrollView)
                let scrollBounds = scroll.map { $0.contentView.bounds }
                preconditionFailure("Calendar timeout on \(step). Provider status \(String(describing: state?.status)) " +
                                    "with \(String(describing: state?.meetingCount)) meetings. " +
                                    "Language, theme, horizon, period and pin: \(String(describing: settings)). " +
                                    "Top row: \(String(describing: state?.topRow)), clip: \(String(describing: scrollBounds)). " +
                                    "Quit title: \(String(describing: Self.quitMenuItem?.title)). Windows \(windows)")
            }
            try! await Task.sleep(for: .milliseconds(30))
        }
        print("PASS: \(step)")
        fflush(stdout)
    }
}

@main
private struct MacCalendarAcceptance: App {
    private let test: CalendarAcceptance
    @StateObject private var desktop: CalendarMacDesktop

    @MainActor init() {
        let environment = ProcessInfo.processInfo.environment
        guard let root = environment["APPTRAVERSE_MAC_CALENDAR_TEST_ROOT"],
              let phase = environment["APPTRAVERSE_MAC_CALENDAR_TEST_PHASE"] else {
            preconditionFailure("Calendar acceptance needs its isolated runner")
        }
        let test = CalendarAcceptance(root: URL(fileURLWithPath: root, isDirectory: true), phase: phase)
        self.test = test
        _desktop = StateObject(wrappedValue: test.desktop)
        Task { @MainActor in await test.run() }
    }

    var body: some Scene {
        MacApplicationScenes(host: desktop.host)
        MenuBarExtra("Calendar Test", systemImage: "calendar") { desktop.statusMenu }
    }
}
