import AppKit
import Foundation
import SwiftUI
@testable import AppTraverseMacUI

private struct SavedCatalog: Codable {
    let rows: [UInt64]
    let mainFrame: CGRect
    let mainWorkArea: CGRect
    let childFrame: CGRect
}

private struct SavedCatalogScroll: Codable {
    let rows: [UInt64]
    let rowIdentity: UInt64
    let nativeTop: CGFloat
    let modelOffset: Int32
    let viewport: CGSize
}

private final class CatalogScenario {
    enum Mode {
        case full, composition, scroll, focus
        case accessibility(voiceOverInput: Bool)
    }

    let host: MacApplicationHost
    let directory: URL
    let evidence: URL
    let cold: Bool
    let mode: Mode

    init(directory: URL, evidence: URL, cold: Bool, mode: Mode) {
        self.directory = directory
        self.evidence = evidence
        self.cold = cold
        self.mode = mode
        host = MacApplicationHost {
            ATCreateWindowCatalogApplicationBridge(directory.path, $0)
        }
    }

    private var main: MacWindowAdapter? { host.window(for: host.primarySceneID) }
    private var list: MacListAdapter? { main?.lists.first }

    private func child(_ index: Int) -> MacWindowAdapter? {
        host.windows.values.first { $0.title == "Window \(index)" || $0.title == "Окно \(index)" }
    }

    private func mounted(_ window: MacWindowAdapter?) -> Bool {
        guard let window else { return false }
        return window.clientSize != nil && host.nativeWindows[window.sceneID] != nil
    }

    private func hasClientSize(_ window: MacWindowAdapter?, _ size: CGSize) -> Bool {
        guard let window, let native = host.nativeWindows[window.sceneID],
              let viewport = window.clientSize,
              let chrome = window.chromeMeasurement else { return false }
        return viewport == size && chrome.width == size.width && native.contentLayoutRect.width == size.width
            && native.contentLayoutRect.height == size.height + chrome.height
    }

    private func isFullscreen(_ adapter: MacWindowAdapter?) -> Bool {
        guard let adapter, let native = host.nativeWindows[adapter.sceneID] else { return false }
        return adapter.snapshot?.state.display?.isFullscreen == true
            && adapter.nativeFullscreen && native.styleMask.contains(.fullScreen)
    }

    private func frameMatches(_ actual: CGRect, _ expected: CGRect) -> Bool {
        abs(actual.minX - expected.minX) <= 1 && abs(actual.minY - expected.minY) <= 1
            && abs(actual.width - expected.width) <= 1 && abs(actual.height - expected.height) <= 1
    }

    private func pressFullscreenKey(_ characters: String, code: UInt16, in window: NSWindow) {
        NSApp.postEvent(NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: [],
            timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
            context: nil, characters: characters, charactersIgnoringModifiers: characters,
            isARepeat: false, keyCode: code)!, atStart: false)
    }

    @MainActor private func focus(_ window: NSWindow) async {
        host.nativeWindows.raise(window, activate: true)
        await wait("native input target is the key window") { NSApp.isActive && window.isKeyWindow }
    }

    private func button(_ title: String) -> MacButtonAdapter {
        main!.buttons.first { $0.title == title }!
    }

    private func close(_ window: MacWindowAdapter) {
        host.nativeWindows.performClose(window.sceneID)
    }

    private func select(_ id: UInt64) { list!.selection.wrappedValue = id }

    private func accessibilityElement(_ identifier: String, in item: Any) -> NSAccessibilityProtocol? {
        guard let element = item as? NSAccessibilityProtocol else { return nil }
        if element.accessibilityIdentifier() == identifier { return element }
        return (element.accessibilityChildren() ?? []).lazy.compactMap {
            self.accessibilityElement(identifier, in: $0)
        }.first
    }

    private func clickRow(_ row: Int, count: Int = 1) {
        let window = host.nativeWindows[host.primarySceneID]!
        let identifier = "list-row-\(list!.rows[row].id)"
        guard let frame = accessibilityElement(identifier, in: window)?.accessibilityFrame(),
              !frame.isEmpty else {
            preconditionFailure("The mounted list does not expose \(identifier).")
        }
        let point = window.convertPoint(fromScreen: NSPoint(x: frame.midX, y: frame.midY))
        let stamp = ProcessInfo.processInfo.systemUptime
        for click in 1...count {
            let timestamp = stamp + Double(click - 1) * 0.08
            NSApp.postEvent(NSEvent.mouseEvent(with: .leftMouseDown, location: point,
                modifierFlags: [], timestamp: timestamp, windowNumber: window.windowNumber,
                context: nil, eventNumber: click * 2, clickCount: click, pressure: 1)!, atStart: false)
            NSApp.postEvent(NSEvent.mouseEvent(with: .leftMouseUp, location: point,
                modifierFlags: [], timestamp: timestamp + 0.02, windowNumber: window.windowNumber,
                context: nil, eventNumber: click * 2 + 1, clickCount: click, pressure: 0)!, atStart: false)
        }
    }

    @discardableResult
    private func captureLayout(_ window: NSWindow, _ name: String, width: CGFloat? = nil) -> Bool {
        let file = evidence.appendingPathComponent(name + ".png")
        guard let image = CGWindowListCreateImage(.null, .optionIncludingWindow,
            CGWindowID(window.windowNumber), [.boundsIgnoreFraming, .bestResolution]) else { return false }
        if let width, abs(CGFloat(image.width) / window.backingScaleFactor - width) > 1 { return false }
        try! NSBitmapImageRep(cgImage: image).representation(using: .png, properties: [:])!.write(to: file)
        return true
    }

    private func menuItem(_ title: String, in menu: NSMenu?) -> NSMenuItem? {
        guard let menu else { return nil }
        for item in menu.items where !item.isHidden && !item.isSeparatorItem {
            if item.title == title { return item }
            if let nested = menuItem(title, in: item.submenu) { return nested }
        }
        return nil
    }

    private func menuChoices(_ group: String) -> [String]? {
        guard let menu = menuItem(group, in: NSApp.mainMenu)?.submenu else { return nil }
        menu.update()
        return menu.items.filter { !$0.isHidden && !$0.isSeparatorItem }.map(\.title)
    }

    @MainActor private func verifyFocusedCatalogMenus(_ window: NSWindow) async {
        var previous = ""
        await wait("the focused catalog owns the native Theme and Language menus") {
            guard NSApp.isActive && window.isKeyWindow else { return false }
            let theme = self.menuChoices("Theme") ?? []
            let language = self.menuChoices("Language") ?? []
            if theme == ["From system", "Light", "Dark", "Soft dark"] && language == ["English", "Русский"] {
                return true
            }
            let groups = NSApp.mainMenu?.items.flatMap { $0.submenu?.items.map(\.title) ?? [] } ?? []
            let diagnostic = "Native menu: Theme=\(theme), Language=\(language), groups=\(groups), " +
                "model=\(self.host.menuGroups.map(\.title)), primaryKey=\(self.host.primaryWindowIsKey)"
            if diagnostic != previous {
                print(diagnostic)
                previous = diagnostic
            }
            return false
        }
    }

    private func catalogControlsMatch(_ labels: [String]) -> Bool {
        guard let main else { return false }
        let buttons = main.buttons.sorted { $0.controlID < $1.controlID }
        return main.lists.map(\.controlID) == [5001] && buttons.map(\.controlID) == [5002, 5003, 5004] &&
            buttons.map(\.title) == labels && main.snapshot?.state.display?.actionControlID == 5300
    }

    private func childControlsMatch(_ adapter: MacWindowAdapter?) -> Bool {
        guard let snapshot = adapter?.snapshot else { return false }
        return snapshot.buttons.isEmpty && snapshot.lists.isEmpty && snapshot.state.display?.actionControlID == 5300
    }

    private func savedFiles() -> [URL] {
        let files = FileManager.default.enumerator(at: directory, includingPropertiesForKeys: nil)
        return (files?.allObjects as? [URL] ?? []).filter { $0.lastPathComponent == "user.bin" }
    }

    @MainActor private func wait(_ name: String, timeout: TimeInterval = 18,
                                 until ready: () -> Bool) async {
        let deadline = Date().addingTimeInterval(timeout)
        while !ready() {
            if Date() >= deadline {
                print("Activation: active=\(NSApp.isActive), policy=\(NSApp.activationPolicy().rawValue), key=\(String(describing: NSApp.keyWindow?.title)), order=\(NSApp.orderedWindows.map(\.title))")
                fflush(stdout)
                fputs("Timed out: \(name). Windows: \(host.windows.values.map(\.title)), sizes: \(host.windows.values.map { ($0.title, $0.clientSize) })\n", stderr)
                exit(1)
            }
            try! await Task.sleep(nanoseconds: 25_000_000)
        }
        print("PASS: \(name)")
        fflush(stdout)
    }

    @MainActor func run() async {
        precondition(ATMacAcceptanceCheckLateNativeReports())

        let snapshot = evidence.appendingPathComponent("catalog.json")
        try! FileManager.default.createDirectory(at: evidence, withIntermediateDirectories: true)
        switch mode {
        case let .accessibility(voiceOverInput):
            await verifyCatalogAccessibility(voiceOverInput: voiceOverInput)
            return
        case .focus:
            await verifyNativeFocus()
            return
        case .scroll:
            await verifyScrollRestoration()
            return
        case .composition:
            await verifyWindowComposition()
            return
        case .full:
            break
        }
        if cold {
            let saved = try! JSONDecoder().decode(SavedCatalog.self, from: Data(contentsOf: snapshot))
            let expected = saved.rows
            await wait("cold launch restores SwiftUI scenes, selected language, and lazy row identities") {
                self.mounted(self.main) && self.main?.title == "Каталог окон"
                    && self.mounted(self.child(2)) && self.child(1) == nil
                    && self.list?.rows.map(\.id) == expected
                    && self.host.menuGroups.last?.items.last?.isSelected == true
                    && self.main?.softenDark == true
            }
            let restoredWindow = host.nativeWindows[host.primarySceneID]!
            let restoredChild = host.nativeWindows[child(2)!.sceneID]!
            await wait("cold launch restores both independently fullscreen windows") {
                self.isFullscreen(self.main) && self.isFullscreen(self.child(2))
            }
            host.setFullscreen(false, window: main!.id)
            host.setFullscreen(false, window: child(2)!.id)
            await wait("exiting fullscreen restores both normal native frames") {
                guard self.main?.nativeFullscreen == false, self.child(2)?.nativeFullscreen == false,
                      let workArea = restoredWindow.screen?.visibleFrame else { return false }
                let width = min(saved.mainFrame.width, workArea.width)
                let height = min(saved.mainFrame.height, workArea.height)
                let x = saved.mainFrame.minX - saved.mainWorkArea.minX
                let y = saved.mainWorkArea.maxY - saved.mainFrame.maxY
                let expectedFrame = CGRect(
                    x: workArea.minX + min(max(x, 0), workArea.width - width),
                    y: workArea.maxY - min(max(y, 0), workArea.height - height) - height,
                    width: width, height: height)
                return self.frameMatches(restoredWindow.frame, expectedFrame)
                    && self.frameMatches(restoredChild.frame, saved.childFrame)
                    && self.hasClientSize(self.child(2), CGSize(width: 210, height: 260))
            }
            await wait("cold main and child keep their respective localized controls") {
                self.catalogControlsMatch(["Добавить", "Открыть", "Удалить"]) && self.childControlsMatch(self.child(2))
            }
            captureLayout(restoredWindow, "cold-main")
            captureLayout(restoredChild, "cold-child")
            select(expected[0])
            await wait("SwiftUI list binding selects the closed row") { self.list?.selectedRow == 0 }
            button("Открыть").click()
            await wait("reopening the cold child mounts its SwiftUI scene") {
                self.mounted(self.child(1)) && self.list?.rows.first?.id == expected[0]
            }
            host.nativeWindows.performClose(host.primarySceneID)
        } else {
            await wait("fresh SwiftUI scene mounts the catalog and three controls") {
                self.mounted(self.main) && self.main?.title == "Window Catalog"
                    && self.main?.buttons.count == 3 && self.list?.rows.isEmpty == true
                    && self.host.menuGroups.last?.items.first?.isSelected == true
            }
            let window = host.nativeWindows[main!.sceneID]!
            await wait("initial catalog semantic size reaches the exact client viewport") {
                guard let state = self.main?.snapshot?.state else { return false }
                return self.hasClientSize(self.main, CGSize(width: state.width, height: state.height))
            }
            let listID = list!.controlID
            let buttonID = button("Add").controlID
            let ids = (main!.buttons.map(\.controlID) + main!.lists.map(\.controlID)).map { NSNumber(value: $0) }
            func solved() -> ATAppleLayoutResult {
                main!.layout.solveViewport(main!.clientSize!, controlIDs: ids) { _, _ in .zero }
            }
            window.setContentSize(CGSize(width: 780, height: 460))
            await wait("wide native resize reflows controls beside the list") {
                guard self.main?.clientSize?.width == 780,
                      self.main!.clientSize!.height < window.contentLayoutRect.height else { return false }
                let frames = solved()
                return frames.frame(forControl: buttonID).minX > frames.frame(forControl: listID).maxX
            }
            captureLayout(window, "wide")
            await wait("the catalog owns its graph controls") {
                self.catalogControlsMatch(["Add", "Open", "Delete"])
            }
            await focus(window)
            await verifyFocusedCatalogMenus(window)
            await wait("main window receives the Windows layout commands") {
                self.host.contextMenuItems.map(\.title) == [
                    "Layout: Automatic", "Layout: Horizontal", "Layout: Vertical",
                    "Reset layout to application default"
                ] && self.host.contextMenuItems.last?.startsSection == true
            }
            host.executeContextMenu(item: 2)
            await wait("Vertical layout stacks controls even in a wide window") {
                let frames = solved()
                return self.host.contextMenuItems[2].isSelected
                    && frames.frame(forControl: buttonID).minY > frames.frame(forControl: listID).maxY
            }
            host.executeContextMenu(item: 1)
            await wait("Horizontal layout puts controls beside the list") {
                let frames = solved()
                return self.host.contextMenuItems[1].isSelected
                    && frames.frame(forControl: buttonID).minX > frames.frame(forControl: listID).maxX
            }
            host.executeContextMenu(item: 3)
            await wait("Reset layout restores the adaptive application default") {
                self.host.contextMenuItems[0].isSelected
            }
            window.setContentSize(CGSize(width: 310, height: 570))
            await wait("tall native resize reflows controls below the list") {
                guard self.main?.clientSize?.width == 310,
                      self.main!.clientSize!.height < window.contentLayoutRect.height else { return false }
                let frames = solved()
                return frames.frame(forControl: buttonID).minY > frames.frame(forControl: listID).maxY
            }
            captureLayout(window, "tall")
            // Fixture sizes setContentSize programmatically, then submits the
            // same completed-resize callback that AppKit sends after tracking.
            let normalMainFrame = window.frame
            let normalMainWorkArea = window.screen!.visibleFrame
            host.nativeWindowChanged(host.primarySceneID, window, commit: true)
            precondition(!button("Open").enabled && !button("Delete").enabled)
            button("Add").click()
            await wait("Add opens an independent SwiftUI child presentation") {
                self.mounted(self.child(1)) && self.list?.selectedRow == 0
                    && self.hasClientSize(self.child(1), CGSize(width: 480, height: 320))
            }
            let nativeMain = host.nativeWindows[main!.sceneID]!
            let nativeChild = host.nativeWindows[child(1)!.sceneID]!
            await focus(nativeChild)
            await wait("the native child has only its fullscreen action and no catalog menu groups") {
                NSApp.isActive && nativeChild.isKeyWindow && self.childControlsMatch(self.child(1)) &&
                    self.menuItem("Theme", in: NSApp.mainMenu) == nil &&
                    self.menuItem("Language", in: NSApp.mainMenu) == nil
            }
            captureLayout(nativeChild, "child-windowed")
            precondition(nativeMain !== nativeChild && nativeMain.tabGroup?.windows.count ?? 1 == 1)
            let first = list!.rows[0].id
            let firstScene = child(1)!.sceneID
            ATMacAcceptanceRequestFrame(child(1)!.id, 160, 140, 400, 280)
            await wait("model frame request delivers its size to SwiftUI layout") {
                self.hasClientSize(self.child(1), CGSize(width: 400, height: 280))
            }
            nativeChild.setContentSize(CGSize(width: 455, height: 320))
            await wait("native resize changes only the child viewport") {
                self.child(1)?.clientSize?.width == 455
            }
            ATMacAcceptanceRequestFrame(child(1)!.id, 160, 140, 400, 280)
            await wait("same semantic frame request still reapplies after native resize") {
                self.hasClientSize(self.child(1), CGSize(width: 400, height: 280))
            }
            host.setFullscreen(true, window: child(1)!.id)
            await wait("child enters fullscreen before a deferred semantic request") {
                self.isFullscreen(self.child(1))
            }
            ATMacAcceptanceRequestFrame(child(1)!.id, 170, 150, 410, 290)
            await wait("fullscreen defers the requested normal client size") {
                self.child(1)?.snapshot?.state.width == 410
                    && self.child(1)?.snapshot?.state.height == 290 && self.isFullscreen(self.child(1))
            }
            host.setFullscreen(false, window: child(1)!.id)
            await wait("fullscreen exit applies the deferred exact client size") {
                self.child(1)?.snapshot?.state.display?.isFullscreen == false
                    && self.child(1)?.nativeFullscreen == false
                    && self.hasClientSize(self.child(1), CGSize(width: 410, height: 290))
            }
            ATMacAcceptanceRequestFrame(child(1)!.id, 160, 140, 400, 280)
            await wait("normal semantic request restores the exact size before remount") {
                self.child(1)?.snapshot?.state.width == 400
                    && self.child(1)?.snapshot?.state.height == 280
                    && self.hasClientSize(self.child(1), CGSize(width: 400, height: 280))
            }
            close(child(1)!)
            await wait("closing the SwiftUI child leaves its lazy model row") {
                self.child(1) == nil && self.list?.rows.first?.text.contains("Closed") == true
            }
            precondition(savedFiles().isEmpty)
            precondition(list!.rows.first?.id == first)
            button("Open").click()
            await wait("Open remounts the same row in a new SwiftUI presentation") {
                self.mounted(self.child(1)) && self.child(1)?.sceneID != firstScene
                    && self.list?.rows.first?.id == first
                    && self.hasClientSize(self.child(1), CGSize(width: 400, height: 280))
            }
            button("Add").click()
            await wait("second Add mounts an independent scene") {
                self.mounted(self.child(2)) && self.list?.selectedRow == 1
            }
            await focus(nativeMain)
            clickRow(0)
            await wait("native list click selects the row by identity") { self.list?.selectedRow == 0 }
            button("Open").click()
            await wait("Open activates the existing independent window") {
                self.host.nativeWindows[self.child(1)!.sceneID]?.isKeyWindow == true
            }
            await focus(nativeMain)
            clickRow(1, count: 2)
            await wait("native list double-click activates its existing window") {
                self.list?.selectedRow == 1 && self.host.nativeWindows[self.child(2)!.sceneID]?.isKeyWindow == true
            }
            host.executeMenu(group: 1, item: 1)
            await wait("SwiftUI Language command localizes all mounted windows and rows") {
                self.main?.title == "Каталог окон" && self.child(1)?.title == "Окно 1"
                    && self.child(2)?.title == "Окно 2"
                    && self.list?.rows.allSatisfy { $0.text.hasPrefix("Окно ") } == true
                    && self.host.menuGroups.last?.items.last?.isSelected == true
                    && self.host.contextMenuItems.first?.title == "Раскладка: автоматически"
            }
            ATMacAcceptanceRequestFrame(child(2)!.id, 180, 160, 210, 260)
            await wait("localized measured toolbar preserves the exact narrow client size") {
                self.hasClientSize(self.child(2), CGSize(width: 210, height: 260))
            }
            close(child(1)!)
            await wait("closing a localized child retains its identity") {
                self.child(1) == nil && self.list?.rows.first?.id == first
            }
            button("Добавить").click()
            await wait("Add opens a third independent desktop window") {
                self.mounted(self.child(3)) && self.list?.selectedRow == 2
            }
            let deleted = host.nativeWindows[child(3)!.sceneID]!
            button("Удалить").click()
            await wait("Delete removes the selected open row and closes its actual desktop window") {
                self.child(3) == nil && self.list?.rows.count == 2 && !deleted.isVisible
            }
            host.executeMenu(group: 0, item: 3)
            await wait("shared Theme command applies Soft dark on both windows") {
                self.main?.softenDark == true && self.child(2)?.softenDark == true
                    && self.host.menuGroups.first?.items.last?.isSelected == true
            }
            let nativeSecond = host.nativeWindows[child(2)!.sceneID]!
            let normalChild = nativeSecond.frame
            let saved = SavedCatalog(rows: list!.rows.map(\.id), mainFrame: normalMainFrame,
                                     mainWorkArea: normalMainWorkArea, childFrame: normalChild)
            await focus(nativeSecond)
            pressFullscreenKey("\u{F70E}", code: 103, in: nativeSecond)
            await wait("fullscreen is localized and applies only to the requested child") {
                self.isFullscreen(self.child(2)) && nativeSecond.isKeyWindow
                    && !self.isFullscreen(self.main)
                    && self.child(2)?.snapshot?.state.display?.actionTitle == "Выйти из полноэкранного режима"
            }
            await wait("the in-window fullscreen action is absent from the application menu") {
                self.menuItem("Выйти из полноэкранного режима", in: NSApp.mainMenu) == nil
            }
            captureLayout(nativeSecond, "child-fullscreen")
            pressFullscreenKey("\u{F70E}", code: 103, in: nativeSecond)
            await wait("F11 also exits the focused child fullscreen without changing the catalog") {
                self.child(2)?.snapshot?.state.display?.isFullscreen == false
                    && !nativeSecond.styleMask.contains(.fullScreen) && !self.isFullscreen(self.main)
                    && self.frameMatches(nativeSecond.frame, normalChild)
            }
            pressFullscreenKey("\u{F70E}", code: 103, in: nativeSecond)
            await wait("F11 re-enters the focused child fullscreen") {
                self.isFullscreen(self.child(2))
            }
            pressFullscreenKey("\u{1B}", code: 53, in: nativeSecond)
            await wait("child exits fullscreen to the same normal frame") {
                !nativeSecond.styleMask.contains(.fullScreen) && self.frameMatches(nativeSecond.frame, normalChild)
            }
            host.setFullscreen(true, window: child(2)!.id)
            await wait("the app action can still enter a fullscreen Space") {
                self.isFullscreen(self.child(2))
            }
            nativeSecond.toggleFullScreen(nil)
            await wait("native fullscreen exit restores the prior window frame") {
                self.child(2)?.snapshot?.state.display?.isFullscreen == false
                    && self.child(2)?.nativeFullscreen == false
                    && !nativeSecond.styleMask.contains(.fullScreen)
                    && self.frameMatches(nativeSecond.frame, normalChild)
            }
            guard let zoom = nativeSecond.standardWindowButton(.zoomButton) else {
                preconditionFailure("The child window requires a native zoom button")
            }
            func clickZoom() {
                let center = zoom.convert(NSPoint(x: zoom.bounds.midX, y: zoom.bounds.midY), to: nil)
                let now = ProcessInfo.processInfo.systemUptime
                for type in [NSEvent.EventType.leftMouseDown, .leftMouseUp] {
                    NSApp.postEvent(NSEvent.mouseEvent(with: type, location: center,
                        modifierFlags: [], timestamp: now, windowNumber: nativeSecond.windowNumber,
                        context: nil, eventNumber: 1, clickCount: 1, pressure: 1)!, atStart: false)
                }
            }
            clickZoom()
            await wait("the green window button maximizes within the desktop work area") {
                guard let workArea = nativeSecond.screen?.visibleFrame else { return false }
                return nativeSecond.isZoomed && nativeSecond.frame.width >= workArea.width - 1
                    && !nativeSecond.styleMask.contains(.fullScreen)
                    && self.child(2)?.snapshot?.state.display?.isFullscreen == false
            }
            clickZoom()
            await wait("the green window button restores the prior window frame") {
                self.frameMatches(nativeSecond.frame, normalChild)
            }
            host.setFullscreen(true, window: main!.id)
            host.setFullscreen(true, window: child(2)!.id)
            await wait("main and child can enter fullscreen independently") {
                self.isFullscreen(self.main) && self.isFullscreen(self.child(2))
            }
            precondition(savedFiles().isEmpty)
            try! JSONEncoder().encode(saved).write(to: snapshot)
            host.requestStop()
        }
    }

    private func nativeScrollList(in window: NSWindow) -> NSScrollView? {
        func find(in view: NSView) -> NSScrollView? {
            // The window itself may have a scroll view for constrained layouts.
            // Search its children first for the overflowing catalog control.
            if let nested = view.subviews.lazy.compactMap(find(in:)).first { return nested }
            if let scroll = view as? NSScrollView, let content = scroll.documentView,
               content.bounds.height > scroll.contentView.bounds.height + 24 {
                return scroll
            }
            return nil
        }
        return window.contentView.flatMap(find(in:))
    }

    private func nativeScrollTop(_ scroll: NSScrollView) -> CGFloat? {
        guard let document = scroll.documentView else { return nil }
        let visible = scroll.documentVisibleRect
        return document.isFlipped ? visible.minY - document.bounds.minY :
            document.bounds.maxY - visible.maxY
    }

    private func sendScrollWheel(_ pixels: Int32, to scrollView: NSScrollView) {
        let event = CGEvent(scrollWheelEvent2Source: nil, units: .pixel, wheelCount: 1,
                            wheel1: pixels, wheel2: 0, wheel3: 0)!
        // Feed the mounted native scroll view the wheel event directly. The fixture
        // does not move the global cursor or write the clip view or model offset.
        scrollView.scrollWheel(with: NSEvent(cgEvent: event)!)
    }

    @MainActor private func verifyScrollRestoration() async {
        let file = evidence.appendingPathComponent("catalog-scroll.json")
        let rowCount = 18
        await wait("native scroll catalog mounts with the LOCAL projection") {
            self.mounted(self.main) && self.list?.scrollAnchor != nil
        }
        let window = host.nativeWindows[host.primarySceneID]!
        if cold {
            let saved = try! JSONDecoder().decode(SavedCatalogScroll.self, from: Data(contentsOf: file))
            await wait("cold catalog restores row identities and the nonzero LOCAL scroll anchor") {
                self.list?.rows.map(\.id) == saved.rows && self.list?.scrollAnchor ==
                    MacListScrollAnchor(rowIdentity: saved.rowIdentity, offsetDip: saved.modelOffset)
            }
            await wait("cold catalog restores the same short viewport") {
                self.hasClientSize(self.main, saved.viewport)
            }
            var lastTop: CGFloat?
            var stableSince: Date?
            await wait("cold native list restores the same partially visible row and clip offset") {
                guard let scroll = self.nativeScrollList(in: window),
                      let top = self.nativeScrollTop(scroll) else { return false }
                if top != lastTop {
                    print("Cold native scroll position=\(top), expected=\(saved.nativeTop)")
                    lastTop = top
                }
                guard abs(top - saved.nativeTop) <= 2 else {
                    stableSince = nil
                    return false
                }
                if stableSince == nil { stableSince = Date() }
                return Date().timeIntervalSince(stableSince!) >= 0.3
            }
            captureLayout(window, "scroll-cold")
        } else {
            precondition(list!.rows.isEmpty)
            for number in 1...rowCount {
                button("Add").click()
                await wait("scroll fixture opens row \(number)") {
                    self.list?.rows.count == number && self.mounted(self.child(number))
                }
                close(child(number)!)
                await wait("scroll fixture retains closed row \(number)") {
                    self.child(number) == nil && self.list?.rows.count == number
                }
            }
            // The wheel event targets this NSScrollView directly. Leave focus
            // to the window server so another app cannot prevent this check.
            host.nativeWindows.raise(window, activate: false)
            window.setContentSize(CGSize(width: window.frame.width, height: 280))
            await wait("the short catalog viewport is mounted") {
                guard let viewport = self.main?.clientSize, viewport.height < 280 else { return false }
                return self.hasClientSize(self.main, viewport)
            }
            // Programmatic sizing only submits a viewport update. Commit the
            // frame through the same path as an interactive resize.
            host.nativeWindowChanged(host.primarySceneID, window, commit: true)
            await wait("SwiftUI hosts an overflowing native scroll view") {
                window.isVisible && self.nativeScrollList(in: window) != nil
            }
            let scroll = nativeScrollList(in: window)!
            try! await Task.sleep(for: .milliseconds(250))
            sendScrollWheel(2_048, to: scroll)
            await wait("native wheel reaches the top before the test scroll") {
                self.nativeScrollTop(scroll).map { abs($0) <= 2 } ?? false
            }
            let wheelDeltas: [Int32] = [107, 5, 7, 11, 13]
            for pixels in wheelDeltas {
                sendScrollWheel(-pixels, to: scroll)
                try! await Task.sleep(for: .milliseconds(650))
                if let top = nativeScrollTop(scroll), top > 24,
                   let anchor = list?.scrollAnchor,
                   anchor.rowIdentity != list!.rows.first?.id, anchor.offsetDip >= 3 {
                    break
                }
            }
            var sample: (anchor: MacListScrollAnchor, top: CGFloat, unchangedSince: Date)?
            await wait("native wheel and LOCAL anchor settle at a partially visible row") {
                guard let top = self.nativeScrollTop(scroll), top > 24,
                      let anchor = self.list?.scrollAnchor,
                      anchor.rowIdentity != self.list!.rows.first?.id, anchor.offsetDip >= 3 else {
                    sample = nil
                    return false
                }
                if let sample, sample.anchor == anchor, abs(sample.top - top) < 0.5 {
                    return Date().timeIntervalSince(sample.unchangedSince) >= 0.5
                }
                sample = (anchor, top, Date())
                return false
            }
            let position = sample!
            print("Seed native scroll position=\(position.top), row=\(position.anchor.rowIdentity), " +
                "offset=\(position.anchor.offsetDip)")
            let saved = SavedCatalogScroll(rows: list!.rows.map(\.id), rowIdentity: position.anchor.rowIdentity,
                                           nativeTop: position.top, modelOffset: position.anchor.offsetDip,
                                           viewport: main!.clientSize!)
            try! JSONEncoder().encode(saved).write(to: file)
            captureLayout(window, "scroll-seed")
        }
        host.requestStop()
    }

    @MainActor private func verifyCatalogAccessibility(voiceOverInput: Bool) async {
        await wait("the fresh catalog mounts with its accessible list") {
            self.mounted(self.main) && self.list?.rows.isEmpty == true &&
                self.catalogControlsMatch(["Add", "Open", "Delete"])
        }
        for number in 1...2 {
            button("Add").click()
            await wait("mount child \(number) for the accessibility fixture") {
                self.mounted(self.child(number)) && self.list?.rows.count == number
            }
            close(child(number)!)
            await wait("retain closed row \(number) for accessible selection") {
                self.child(number) == nil && self.list?.rows.count == number
            }
        }
        host.executeMenu(group: 1, item: 1)
        let window = host.nativeWindows[host.primarySceneID]!
        let rowID = "list-row-\(list!.rows[0].id)"
        await wait("the catalog mounts the Russian Open button and two closed rows") {
            self.main?.title == "Каталог окон" && self.list?.selectedRow == 1 &&
                self.catalogControlsMatch(["Добавить", "Открыть", "Удалить"])
        }
        func mountedElement(_ identifier: String) -> NSAccessibilityProtocol? {
            accessibilityElement(identifier, in: window) ??
                window.contentView.flatMap { accessibilityElement(identifier, in: $0) }
        }
        let inputTimeout: TimeInterval = voiceOverInput ? 180 : 18
        if voiceOverInput {
            await focus(window)
            print("READY: Enable VoiceOver and activate the row \(list!.rows[0].text) with VO-Space.")
            fflush(stdout)
        } else {
            await wait("the selected window exposes the first SwiftUI row for native AX Press") {
                mountedElement(rowID) != nil
            }
            let row = mountedElement(rowID)!
            precondition((row.accessibilityCustomActions() ?? []).isEmpty)
            let pressed = row.accessibilityPerformPress()
            precondition(pressed, "The catalog row did not accept native AX Press.")
        }
        await wait("accessibility input selects the closed first row without opening it", timeout: inputTimeout) {
            (!voiceOverInput || NSWorkspace.shared.isVoiceOverEnabled) &&
                self.list?.selectedRow == 0 && self.child(1) == nil && self.child(2) == nil
        }
        if voiceOverInput {
            print("READY: Activate the button «Открыть» with VO-Space.")
            fflush(stdout)
        } else {
            let buttonID = "button-\(button("Открыть").id)"
            await wait("the Open button exposes its localized accessibility label") {
                guard let open = mountedElement(buttonID) else { return false }
                return open.accessibilityLabel() == "Открыть" || open.accessibilityTitle() == "Открыть"
            }
            let pressed = mountedElement(buttonID)!.accessibilityPerformPress()
            precondition(pressed, "The localized Open button did not accept native AX Press.")
        }
        await wait("accessibility activation opens only the selected child", timeout: inputTimeout) {
            (!voiceOverInput || NSWorkspace.shared.isVoiceOverEnabled) &&
                self.mounted(self.child(1)) && self.child(2) == nil && self.list?.selectedRow == 0
        }
        captureLayout(window, "catalog-accessibility")
        host.requestStop()
    }

    @MainActor private func verifyNativeFocus() async {
        await wait("the fresh catalog mounts for native focus") {
            self.mounted(self.main) && self.catalogControlsMatch(["Add", "Open", "Delete"])
        }
        let catalog = host.nativeWindows[host.primarySceneID]!
        await focus(catalog)
        await verifyFocusedCatalogMenus(catalog)
        let theme = menuItem("Theme", in: NSApp.mainMenu)!.submenu!
        guard let index = theme.items.firstIndex(where: {
            $0.title == "Soft dark" && !$0.isHidden && $0.isEnabled && $0.action != nil
        }) else {
            preconditionFailure("The native Theme menu has no Soft dark action.")
        }
        theme.performActionForItem(at: index)
        await wait("the native menu command changes the catalog theme") {
            self.main?.softenDark == true
        }

        button("Add").click()
        await wait("the native focus fixture mounts an independent child") {
            self.mounted(self.child(1)) && self.childControlsMatch(self.child(1))
        }
        let childWindow = host.nativeWindows[child(1)!.sceneID]!
        await focus(childWindow)
        await wait("the focused child has no native catalog menu commands") {
            self.menuItem("Theme", in: NSApp.mainMenu) == nil &&
                self.menuItem("Language", in: NSApp.mainMenu) == nil
        }
        let normalFrame = childWindow.frame
        pressFullscreenKey("\u{F70E}", code: 103, in: childWindow)
        await wait("F11 enters fullscreen only in the focused child") {
            childWindow.isKeyWindow && self.isFullscreen(self.child(1)) && !self.isFullscreen(self.main)
        }
        pressFullscreenKey("\u{F70E}", code: 103, in: childWindow)
        await wait("F11 exits child fullscreen and restores its frame") {
            !childWindow.styleMask.contains(.fullScreen) && self.child(1)?.nativeFullscreen == false &&
                self.child(1)?.snapshot?.state.display?.isFullscreen == false &&
                self.frameMatches(childWindow.frame, normalFrame) && !self.isFullscreen(self.main)
        }
        await focus(childWindow)
        pressFullscreenKey("\u{F70E}", code: 103, in: childWindow)
        await wait("F11 re-enters native fullscreen") { self.isFullscreen(self.child(1)) }
        pressFullscreenKey("\u{1B}", code: 53, in: childWindow)
        await wait("Escape exits child fullscreen and restores its frame") {
            !childWindow.styleMask.contains(.fullScreen) && self.child(1)?.nativeFullscreen == false &&
                self.child(1)?.snapshot?.state.display?.isFullscreen == false &&
                self.frameMatches(childWindow.frame, normalFrame) && !self.isFullscreen(self.main)
        }
        await focus(catalog)
        await verifyFocusedCatalogMenus(catalog)
        host.requestStop()
    }

    @MainActor private func verifyWindowComposition() async {
        await wait("the native catalog mounts with its own list and actions") {
            self.mounted(self.main) && self.catalogControlsMatch(["Add", "Open", "Delete"])
        }
        let identityFile = evidence.appendingPathComponent("composition-rows.json")
        let phase: String
        if cold {
            let rows = try! JSONDecoder().decode([UInt64].self, from: Data(contentsOf: identityFile))
            await wait("the cold catalog restores the same child holder") {
                self.list?.rows.map(\.id) == rows && self.mounted(self.child(1))
            }
            phase = "composition-cold"
        } else {
            precondition(list!.rows.isEmpty)
            button("Add").click()
            await wait("Add opens an independent native child") {
                self.list?.rows.count == 1 && self.mounted(self.child(1))
            }
            try! JSONEncoder().encode(list!.rows.map(\.id)).write(to: identityFile)
            phase = "composition-seed"
        }
        await wait("the native child has its own fullscreen action and no catalog actions") {
            self.childControlsMatch(self.child(1))
        }
        let catalogWindow = host.nativeWindows[main!.sceneID]!
        let childWindow = host.nativeWindows[child(1)!.sceneID]!
        precondition(catalogWindow !== childWindow)
        captureLayout(catalogWindow, phase + "-main")
        captureLayout(childWindow, phase + "-child")
        let catalog = main!
        let ids = (catalog.buttons.map(\.controlID) + catalog.lists.map(\.controlID)).map { NSNumber(value: $0) }
        let initialFrame = catalogWindow.frame
        let initialWidth = catalog.clientSize!.width
        catalogWindow.setContentSize(CGSize(width: 310, height: 570))
        await wait("narrow native resize places only the catalog actions below its list") {
            guard let viewport = catalog.clientSize, viewport.width == 310,
                  catalogWindow.frame.width == 310 else { return false }
            let layout = catalog.layout.solveViewport(viewport, controlIDs: ids) { _, _ in .zero }
            return layout.frame(forControl: 5002).minY > layout.frame(forControl: 5001).maxY &&
                self.childControlsMatch(self.child(1))
        }
        await wait("WindowServer has rendered the narrow catalog frame") {
            self.captureLayout(catalogWindow, phase + "-narrow", width: 310)
        }
        catalogWindow.setFrame(initialFrame, display: true)
        await wait("restoring the native frame restores the catalog viewport") {
            catalog.clientSize?.width == initialWidth
        }
        host.requestStop()
    }

    func verifyShutdown(_ status: Int32) {
        precondition(status == 0, "Model shutdown failed: \(status)")
        let files = savedFiles()
        precondition(files.count == 2 && files.contains { $0.deletingLastPathComponent().lastPathComponent == "local" })
        precondition(files.allSatisfy { !(try! Data(contentsOf: $0)).isEmpty })
        precondition(host.windows.isEmpty && host.buttons.isEmpty && host.lists.isEmpty)
        print("PASS: SwiftUI teardown saved separate USER and LOCAL")
        exit(status)
    }
}

@main
private struct MacWindowCatalogAcceptance: App {
    @StateObject private var host: MacApplicationHost

    init() {
        ATRegisterWindowCatalogApplication()
        let arguments = CommandLine.arguments
        func argument(_ name: String) -> URL {
            return URL(fileURLWithPath: arguments[arguments.firstIndex(of: name)! + 1])
        }
        let mode: CatalogScenario.Mode
        if arguments.contains("--catalog-accessibility-only") {
            mode = .accessibility(voiceOverInput: arguments.contains("--voice-over-input"))
        } else if arguments.contains("--catalog-focus-only") {
            mode = .focus
        } else if arguments.contains("--scroll-only") {
            mode = .scroll
        } else if arguments.contains("--composition-only") {
            mode = .composition
        } else {
            mode = .full
        }
        let scenario = CatalogScenario(directory: argument("--state-dir"), evidence: argument("--artifacts"),
                                       cold: arguments.contains("--cold"), mode: mode)
        _host = StateObject(wrappedValue: scenario.host)
        scenario.host.onFinished = { scenario.verifyShutdown($0) }
        Task { await scenario.run() }
    }

    var body: some Scene { MacApplicationScenes(host: host) }
}
