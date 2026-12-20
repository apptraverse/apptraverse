import CoreFoundation
import Foundation
import SwiftUI
import UIKit
@testable import AppTraverseIosUI

private func require(_ value: @autoclosure () -> Bool, _ message: String) {
    if !value() { fatalError("iOS acceptance: " + message) }
}

private final class ListCommandSink: IosUiCommandSink {
    var selected: [Int] = []
    var activated: [Int] = []
    var scrolls: [IosListScrollAnchor] = []
    var scrollTokens: [UInt64] = []
    func clickButton(_ token: UInt64) {}
    func selectListRow(_ row: Int, token: UInt64) { selected.append(row) }
    func activateListRow(_ row: Int, token: UInt64) { activated.append(row) }
    func reportListScrollRowIdentity(_ rowIdentity: UInt64, offsetDip: Int32, token: UInt64) {
        scrolls.append(IosListScrollAnchor(rowIdentity: rowIdentity, offsetDip: offsetDip))
        scrollTokens.append(token)
    }
}

private func testDisplayedRowIdentity() {
    let sink = ListCommandSink()
    let adapter = IosListAdapter(token: 123, commandSink: sink)
    let a = IosListRowSnapshot(id: 1001, text: "A")
    let b = IosListRowSnapshot(id: 1002, text: "B")
    adapter.rows = [b]
    adapter.select(a.id)
    adapter.activate(a.id)
    require(sink.selected.isEmpty && sink.activated.isEmpty, "removed displayed row sent intent to replacement")
    adapter.select(b.id)
    adapter.activate(b.id)
    require(sink.selected == [0] && sink.activated == [0], "displayed identity did not resolve current mirror index")
    adapter.disconnect()
    adapter.select(b.id)
    adapter.activate(b.id)
    require(sink.selected == [0] && sink.activated == [0], "unloaded row reached command sink")
    print("PASS: SwiftUI list identity and detached callback boundary"); fflush(stdout)
}

private func testLocalListScrollBoundary() {
    let sink = ListCommandSink()
    let adapter = IosListAdapter(token: 124, commandSink: sink)
    let a = IosListRowSnapshot(id: 1001, text: "A")
    let b = IosListRowSnapshot(id: 1002, text: "B")
    let saved = IosListScrollAnchor(rowIdentity: b.id, offsetDip: 13)
    let observed = IosListScrollAnchor(rowIdentity: b.id, offsetDip: 27)

    adapter.sync(rows: [a, b], selectedRow: nil, scrollAnchor: saved)
    require(adapter.scrollAnchor == saved && sink.scrolls.isEmpty, "restoring an anchor sent user intent")
    adapter.sync(rows: [a], selectedRow: nil, scrollAnchor: saved)
    require(adapter.scrollAnchor == saved, "unavailable row lost its LOCAL preference")
    adapter.recordScroll(observed)
    adapter.flushScrollObservation()
    require(sink.scrolls.isEmpty, "unavailable row reported a scroll command")

    adapter.sync(rows: [b, a], selectedRow: nil, scrollAnchor: saved)
    require(adapter.scrollAnchor == saved && sink.scrolls.isEmpty, "row reorder changed the restored anchor")
    adapter.recordScroll(observed)
    adapter.flushScrollObservation()
    adapter.recordScroll(observed)
    adapter.flushScrollObservation()
    adapter.recordScroll(IosListScrollAnchor(rowIdentity: b.id, offsetDip: 31))
    adapter.disconnect()
    adapter.flushScrollObservation()
    require(sink.scrolls == [observed] && sink.scrollTokens == [124],
            "duplicate or unloaded scroll reached the command sink")
    print("PASS: SwiftUI LOCAL list scroll identity and callback boundary"); fflush(stdout)
}

private struct Expected: Codable {
    var rows: [UInt64]
    var labels: [String]
    var active: UInt64
    var closed: UInt64
    var selected: Int?
    var settingsPresented: Bool
}

private final class Acceptance {
    struct Step {
        let name: String
        let action: () -> Void
        let ready: () -> Bool
        let check: () -> Void
    }
    let root: URL
    let cold: Bool
    let osBackground: Bool
    let host: IosApplicationHost
    var steps: [Step] = []
    var index = 0
    var deadline = Date.distantPast
    var started = false
    var firstIdentity: UInt64 = 0
    var thirdIdentity: UInt64 = 0
    var expected: Expected?
    var retainedBridge: ObjectIdentifier?
    var retainedScenes: [UInt64: ObjectIdentifier] = [:]
    var retainedButtons: [UInt64: ObjectIdentifier] = [:]
    var retainedLists: [UInt64: ObjectIdentifier] = [:]
    var retainedWindow: ObjectIdentifier?
    var retainedActive: UInt64?
    var firstSavedUser: Data?
    var observedOsDeactivation = false
    var systemDark = false
    var osObserver: NSObjectProtocol?
    init(root: URL, cold: Bool, osBackground: Bool, host: IosApplicationHost) {
        self.root = root; self.cold = cold; self.osBackground = osBackground; self.host = host
    }
    var list: IosListAdapter? { host.lists.values.first }
    var main: IosWindowSceneModel? { host.mainScene }
    func child(_ n: Int) -> IosWindowSceneModel? {
        host.scenes.values.first { $0.title == "Window \(n)" || $0.title == "Окно \(n)" }
    }
    func button(_ title: String) -> IosButtonAdapter? {
        host.activeScene?.buttons.first { $0.title == title && $0.enabled }
    }
    func click(_ title: String) { button(title)!.click() }
    func goMain() { host.selectPage(host.pageTokens[0]) }

    var activeLayout: ATAppleLayoutResult? {
        guard let scene = host.activeScene, let snapshot = scene.snapshot,
              host.latestViewport.width > 0, host.latestViewport.height > 0 else { return nil }
        let ids = (snapshot.buttons.map(\.controlID) + snapshot.lists.map(\.controlID))
            .map { NSNumber(value: $0) }
        return snapshot.state.layout.solveViewport(host.latestViewport, controlIDs: ids) { _, _ in .zero }
    }

    var activeControlsFit: Bool {
        guard let scene = host.activeScene, let layout = activeLayout else { return false }
        return scene.buttons.allSatisfy { button in
            let frame = layout.frame(forControl: button.controlID)
            return !frame.isEmpty && frame.minX >= 0 && frame.minY >= 0 &&
                frame.maxX <= host.latestViewport.width + 1 && frame.maxY <= host.latestViewport.height + 1
        }
    }

    func catalogLayoutIsHorizontal(_ horizontal: Bool) -> Bool {
        guard host.activeToken == main?.id, let layout = activeLayout,
              let add = button("Add"), let list else { return false }
        let listFrame = layout.frame(forControl: list.controlID)
        let buttonFrame = layout.frame(forControl: add.controlID)
        return horizontal ? buttonFrame.minX >= listFrame.maxX : buttonFrame.minY >= listFrame.maxY
    }

    var window: UIWindow? {
        UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }
            .flatMap(\.windows).first { $0.isKeyWindow }
    }
    func rotate(_ orientations: UIInterfaceOrientationMask) {
        let scene = window!.windowScene!
        window!.rootViewController!.setNeedsUpdateOfSupportedInterfaceOrientations()
        scene.requestGeometryUpdate(.iOS(interfaceOrientations: orientations)) { error in
            print("GEOMETRY_REQUEST_ERROR: \(error)"); fflush(stdout)
        }
    }
    func selectRow(_ row: Int) { list!.select(list!.rows[row].id) }
    func userFiles() -> [URL] {
        (FileManager.default.enumerator(at: root.appendingPathComponent("profile"),
            includingPropertiesForKeys: nil)?.allObjects as? [URL] ?? [])
            .filter { $0.lastPathComponent == "user.bin" }
    }
    func requireSeparateStores() {
        let files = userFiles()
        require(files.count == 2 && files.contains { $0.deletingLastPathComponent().lastPathComponent == "local" },
                "expected separate USER and LOCAL files")
    }
    func rememberLiveSession() {
        retainedBridge = ObjectIdentifier(host.bridge)
        retainedScenes = host.scenes.mapValues { ObjectIdentifier($0) }
        retainedButtons = host.buttons.mapValues { ObjectIdentifier($0) }
        retainedLists = host.lists.mapValues { ObjectIdentifier($0) }
        retainedWindow = ObjectIdentifier(window!)
        retainedActive = host.activeToken
    }
    func requireSameLiveSession(activeUnchanged: Bool = true) {
        require(host.isRunning && host.lastModelExitCode() == nil, "deactivation ended the model session")
        require(ObjectIdentifier(host.bridge) == retainedBridge, "deactivation replaced the bridge/runtime")
        require(host.scenes.mapValues { ObjectIdentifier($0) } == retainedScenes, "deactivation replaced scenes/presenters")
        require(host.buttons.mapValues { ObjectIdentifier($0) } == retainedButtons, "deactivation replaced button adapters/presenters")
        require(host.lists.mapValues { ObjectIdentifier($0) } == retainedLists, "deactivation replaced list adapters/presenters")
        require(ObjectIdentifier(window!) == retainedWindow, "deactivation replaced the native window")
        require(host.activeScene != nil, "deactivation exposed the loading placeholder")
        if activeUnchanged { require(host.activeToken == retainedActive, "deactivation changed active page") }
    }
    func savedUser() -> Data? {
        guard let file = userFiles().first(where: { $0.deletingLastPathComponent().lastPathComponent != "local" }) else { return nil }
        return try? Data(contentsOf: file)
    }
    func recordExpected() {
        expected = Expected(rows: list!.rows.map(\.id), labels: list!.rows.map(\.text),
                            active: host.activeScene!.identity, closed: thirdIdentity,
                            selected: list!.selectedRow,
                            settingsPresented: host.settingsState!.isPresented)
        try! JSONEncoder().encode(expected!).write(to: root.appendingPathComponent("expected.json"))
    }
    func snapshot(_ name: String) {
        guard let window else { fatalError("No UIWindow for capture") }
        let renderer = UIGraphicsImageRenderer(bounds: window.bounds)
        let data = renderer.pngData { _ in
            window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
        }
        try! data.write(to: root.appendingPathComponent(name + ".png"))
    }
    func step(_ name: String, action: @escaping () -> Void = {},
              ready: @escaping () -> Bool, check: @escaping () -> Void = {}) {
        steps.append(Step(name: name, action: action, ready: ready, check: check))
    }
    func start() {
        guard !started else { return }; started = true
        testDisplayedRowIdentity()
        testLocalListScrollBoundary()
        try! FileManager.default.createDirectory(at: root, withIntermediateDirectories: true)
        if cold {
            expected = try! JSONDecoder().decode(Expected.self,
                from: Data(contentsOf: root.appendingPathComponent("expected.json")))
            step("cold mobile graph, locale and identity", ready: {
                self.main?.title == "Каталог окон" && self.list?.rows.count == 2 && self.host.activeScene != nil &&
                    self.host.activeScene?.snapshot?.state.softenDark == true
            }, check: {
                require(self.list!.rows.map(\.id) == self.expected!.rows, "cold identity changed")
                require(self.list!.rows.map(\.text) == self.expected!.labels, "cold labels changed")
                require(self.host.activeScene!.identity == self.expected!.active, "cold active page lost")
                require(self.list!.selectedRow == self.expected!.selected, "cold selected holder lost")
                require(self.child(3) == nil, "cold closed child eagerly activated")
                require(self.host.settingsState?.isPresented == self.expected!.settingsPresented,
                        "cold settings visibility lost")
                self.snapshot("cold-restored")
            })
            step("cold settings can be dismissed from the restored model", action: {
                self.host.setSettingsPresented(false)
            }, ready: {
                self.host.settingsState?.isPresented == false &&
                    self.window?.rootViewController?.presentedViewController == nil
            })
            step("cold main page", action: { self.goMain() }, ready: {
                self.host.activeToken == self.main?.id
            }, check: {
                let buttons = self.main!.buttons.sorted { $0.controlID < $1.controlID }
                require(self.main!.lists.map(\.controlID) == [5001] &&
                        buttons.map(\.controlID) == [5002, 5003, 5004] &&
                        buttons.map(\.title) == ["Добавить", "Открыть", "Удалить"], "cold main controls changed")
                self.snapshot("cold-main")
            })
            step("cold SwiftUI list selection", action: { self.selectRow(1) }, ready: {
                self.list?.selectedRow == 1
            })
            step("cold closed page reopens", action: { self.click("Открыть") }, ready: {
                self.child(3) != nil && self.host.activeToken == self.child(3)?.id
            }, check: {
                let child = self.child(3)!
                require(child.identity == self.expected!.closed, "cold reopened window identity changed")
                require(child.lists.isEmpty && child.buttons.map(\.controlID) == [5006] &&
                        child.buttons.map(\.title) == ["Закрыть"], "cold child must own only Close")
                self.snapshot("cold-child")
            })
        } else { seed() }
        if !osBackground || cold {
            step("orderly shutdown", action: { self.host.requestStop() }, ready: {
                self.host.lastModelExitCode() == 0 && self.host.scenes.isEmpty
            }, check: {
                self.requireSeparateStores()
            })
        }
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.2) { self.begin() }
    }
    func seed() {
        step("initial model-driven catalog", ready: {
            self.main != nil && self.host.activeToken == self.main!.id && self.main?.snapshot?.buttons.count == 3 && self.catalogLayoutIsHorizontal(false)
        }, check: {
            require(self.list!.rows.isEmpty, "fresh catalog must be empty")
            require(self.main!.lists.map(\.controlID) == [5001], "main must own the Catalog list")
            let buttons = self.main!.buttons.sorted { $0.controlID < $1.controlID }
            require(buttons.map(\.controlID) == [5002, 5003, 5004] &&
                    buttons.map(\.title) == ["Add", "Open", "Delete"], "main Catalog action placement")
            require(self.userFiles().isEmpty, "fresh profile unexpectedly loaded")
            self.systemDark = self.window!.traitCollection.userInterfaceStyle == .dark
            require(self.host.latestSettings?.dark == self.systemDark, "incorrect initial system appearance")
            self.snapshot("initial-main")
        })
        step("landscape reflows the catalog beside its list", action: { self.rotate(.landscapeLeft) }, ready: {
            self.host.latestViewport.width > self.host.latestViewport.height &&
                self.catalogLayoutIsHorizontal(true)
        }, check: { self.snapshot("landscape-main") })
        step("portrait reflows the catalog below its list", action: { self.rotate(.portrait) }, ready: {
            self.host.latestViewport.height > self.host.latestViewport.width &&
                self.catalogLayoutIsHorizontal(false)
        }, check: { self.snapshot("portrait-main") })
        step("Add and mobile active page", action: { self.click("Add") }, ready: {
            self.list?.rows.count == 1 && self.child(1) != nil && self.host.activeToken == self.child(1)?.id && self.activeControlsFit
        }, check: {
            self.firstIdentity = self.list!.rows[0].id
            require(self.host.pageTokens.count == 2, "mobile ring missing child")
            require(self.child(1)!.lists.isEmpty &&
                    self.child(1)!.buttons.map(\.controlID) == [5006] &&
                    self.child(1)!.buttons.map(\.title) == ["Close"], "child must own only Close")
            self.snapshot("child")
        })
        step("landscape viewport and SwiftUI Close layout", action: { self.rotate(.landscapeLeft) }, ready: {
            self.window!.bounds.width > self.window!.bounds.height && self.activeControlsFit
        }, check: { self.snapshot("landscape-child") })
        step("portrait viewport and SwiftUI Close layout", action: { self.rotate(.portrait) }, ready: {
            self.window!.bounds.height > self.window!.bounds.width && self.activeControlsFit
        })
        step("child Close through model button", action: { let button = self.button("Close")!; button.click(); button.click() }, ready: {
            self.child(1) == nil && self.list!.rows[0].text.contains("Closed") && self.host.activeToken == self.main?.id
        }, check: {
            require(self.userFiles().isEmpty, "child close wrote disk USER")
        })
        step("Open restores same identity", action: { self.click("Open") }, ready: {
            self.child(1) != nil && self.host.activeToken == self.child(1)?.id
        }, check: { require(self.list!.rows[0].id == self.firstIdentity, "Open replaced holder") })
        step("page navigation is model driven", action: { self.goMain() }, ready: {
            self.host.activeToken == self.main?.id
        })
        step("second independent clone", action: { self.click("Add") }, ready: {
            self.child(2) != nil && self.list!.rows.count == 2
        }, check: { require(self.list!.rows[0].id != self.list!.rows[1].id, "clone aliases holder") })
        step("return to main", action: { self.goMain() }, ready: {
            self.host.activeToken == self.main?.id
        })
        step("SwiftUI row selection reaches model", action: { self.selectRow(0) }, ready: {
            self.list?.selectedRow == 0
        })
        step("SwiftUI row activation opens the selected page", action: {
            self.list!.activate(self.list!.rows[0].id)
        }, ready: { self.host.activeToken == self.child(1)?.id })
        step("SwiftUI pager returns to catalog", action: { self.goMain() }, ready: {
            self.host.activeToken == self.main?.id
        })
        step("a forced app theme keeps the system appearance observation intact", action: {
            self.host.executeMenu(group: 0, item: self.systemDark ? 1 : 2)
        }, ready: {
            self.main?.snapshot?.state.theme == (self.systemDark ? 1 : 2)
        }, check: {
            require(self.host.latestSettings?.dark == self.systemDark, "app theme contaminated the OS observation")
            require((self.window!.traitCollection.userInterfaceStyle == .dark) == self.systemDark,
                    "app theme overrode the scene that supplies OS observations")
        })
        step("theme menu projects Soft Dark to all pages", action: {
            self.host.executeMenu(group: 0, item: 3)
        }, ready: {
            self.main?.snapshot?.state.softenDark == true &&
                self.child(1)?.snapshot?.state.softenDark == true &&
                self.host.settingsState?.groups.first?.items.last?.isSelected == true
        })
        step("localization across pages", action: { self.host.executeMenu(group: 1, item: 1) }, ready: {
            self.main?.title == "Каталог окон" && self.child(1)?.title == "Окно 1"
                && self.child(2)?.title == "Окно 2" && self.host.settingsState?.title == "Настройки"
        }, check: { self.snapshot("localized-main") })
        step("Delete removes selected page", action: { self.click("Удалить") }, ready: {
            self.list!.rows.count == 1 && self.child(1) == nil
        })
        step("third clone", action: { self.click("Добавить") }, ready: {
            self.child(3) != nil && self.host.activeToken == self.child(3)?.id
        }, check: { self.thirdIdentity = self.child(3)!.identity })
        step("localized Close and lazy page", action: { self.click("Закрыть") }, ready: {
            self.child(3) == nil && self.list!.rows.count == 2 && self.host.activeToken == self.main?.id
        })
        step("main after predecessor selection", action: { self.goMain() }, ready: { self.host.activeToken == self.main?.id })
        step("select retained open page", action: { self.selectRow(0) }, ready: { self.list?.selectedRow == 0 })
        step("final active page", action: { self.click("Открыть") }, ready: {
            self.host.activeToken == self.child(2)?.id
        }, check: {
            self.recordExpected()
            self.rememberLiveSession()
        })
        if osBackground { return }
        step("native deactivation saves without unloading", action: {
            self.host.sceneWillDeactivate()
            self.host.sceneDidEnterBackground()
        }, ready: {
            self.host.lastBackgroundSaveExitCode() == 0 && self.savedUser() != nil
        }, check: {
            self.requireSameLiveSession()
            self.requireSeparateStores()
            self.firstSavedUser = self.savedUser()!
            self.snapshot("inactive-retained")
        })
        step("activation retains bridge and presenters", action: {
            self.host.sceneDidBecomeActive()
        }, ready: { self.host.activeScene != nil }, check: {
            self.requireSameLiveSession()
            require(self.list!.rows.map(\.id) == self.expected!.rows, "activation lost holder identity")
            require(self.list!.rows.map(\.text) == self.expected!.labels, "activation lost locale/closed state")
            require(self.child(3) == nil, "activation loaded a closed child")
            self.snapshot("foreground-retained")
        })
        step("rapid lifecycle saves later accepted navigation", action: {
            // Queue a model command immediately before saving, without waiting
            // for its publication. Repeated lifecycle notifications must not
            // lose this work or create a new model/UI session.
            self.host.selectPage(self.main!.id)
            self.host.setSettingsPresented(true)
            self.host.sceneWillDeactivate()
            self.host.sceneDidBecomeActive()
            self.host.sceneWillDeactivate()
            self.host.sceneDidEnterBackground()
        }, ready: {
            self.host.lastBackgroundSaveExitCode() == 0 &&
                self.host.activeToken == self.main?.id && self.savedUser() != self.firstSavedUser
                && self.host.settingsState?.isPresented == true
        }, check: {
            self.requireSameLiveSession(activeUnchanged: false)
            self.recordExpected()
            self.requireSeparateStores()
        })
        step("reactivation continues the same live session", action: {
            self.host.sceneDidBecomeActive()
        }, ready: { self.host.activeToken == self.main?.id }, check: {
            self.requireSameLiveSession(activeUnchanged: false)
        })
    }
    func waitForOsReactivation() {
        osObserver = NotificationCenter.default.addObserver(
            forName: UIApplication.willResignActiveNotification, object: nil, queue: .main
        ) { [weak self] _ in self?.observedOsDeactivation = true }
        try! Data("READY".utf8).write(to: root.appendingPathComponent("ready-os-background"))
        print("IOS_OS_BACKGROUND_READY \(index)"); fflush(stdout)
        deadline = Date().addingTimeInterval(180)
        pollOsReactivation()
    }
    func pollOsReactivation() {
        if observedOsDeactivation && host.applicationActive && UIApplication.shared.applicationState == .active &&
            host.lastBackgroundSaveExitCode() == 0 {
            requireSameLiveSession()
            requireSeparateStores()
            firstSavedUser = savedUser()!
            snapshot("os-foreground-retained")
            // Real reactivation must accept further model work. The external
            // runner performs a second OS deactivation after this publishes.
            host.selectPage(main!.id)
            deadline = Date().addingTimeInterval(30)
            pollOsContinuation()
            return
        }
        require(Date() < deadline, "OS fixture never reactivated with saved live session")
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.05) { self.pollOsReactivation() }
    }
    func pollOsContinuation() {
        if host.activeToken == main?.id {
            requireSameLiveSession(activeUnchanged: false)
            require(savedUser() == firstSavedUser, "foreground navigation unexpectedly wrote disk USER")
            recordExpected()
            let result: [String: Any] = ["status": "PASS", "pid": ProcessInfo.processInfo.processIdentifier,
                                       "same_live_session": true]
            try! JSONSerialization.data(withJSONObject: result, options: [.prettyPrinted])
                .write(to: root.appendingPathComponent("result-os-resume.json"))
            try! Data("READY".utf8).write(to: root.appendingPathComponent("ready-os-second-background"))
            print("IOS_OS_LIVE_RESUME_PASS"); fflush(stdout)
            return
        }
        require(Date() < deadline, "OS reactivation did not accept further navigation")
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.05) { self.pollOsContinuation() }
    }

    func begin() {
        if index == steps.count {
            if osBackground && !cold {
                require(UIApplication.shared.applicationState == .active, "OS fixture must be active before background")
                require(userFiles().isEmpty, "OS fixture saved before the native lifecycle transition")
                waitForOsReactivation()
                return
            }
            let result: [String: Any] = ["status": "PASS", "checkpoints": index, "cold": cold]
            try! JSONSerialization.data(withJSONObject: result, options: [.prettyPrinted]).write(to: root.appendingPathComponent(cold ? "result-cold.json" : "result-seed.json"))
            print("IOS_ACCEPTANCE_PASS \(index)"); fflush(stdout); exit(0)
        }
        deadline = Date().addingTimeInterval(30)
        steps[index].action(); poll()
    }
    func poll() {
        let item = steps[index]
        if item.ready() {
            item.check(); print("PASS: " + item.name); fflush(stdout); index += 1
            DispatchQueue.main.asyncAfter(deadline: .now() + 0.15) { self.begin() }
        } else if Date() > deadline {
            snapshot("failure")
            fatalError("Timed out: " + item.name)
        } else {
            DispatchQueue.main.asyncAfter(deadline: .now() + 0.03) { self.poll() }
        }
    }
}

private func profileArgument(_ name: String, in arguments: [String]) -> String? {
    guard let index = arguments.firstIndex(of: name) else { return nil }
    require(arguments.indices.contains(index + 1), "missing value for \(name)")
    return arguments[index + 1]
}

private func isMountedScrollRun(_ runID: String) -> Bool {
    let prefix = "xcui-scroll-"
    return runID.hasPrefix(prefix) &&
        UUID(uuidString: String(runID.dropFirst(prefix.count))) != nil
}

private func transferMountedScrollUser(from source: URL, to destination: URL, seed: Bool) throws {
    let sourceUser = try Data(contentsOf: source.appendingPathComponent("user.bin"))
    let sourceLocal = try Data(contentsOf: source.appendingPathComponent("local/user.bin"))
    let destinationUser = destination.appendingPathComponent("user.bin")
    let destinationLocal = destination.appendingPathComponent("local/user.bin")
    require(!sourceUser.isEmpty && !sourceLocal.isEmpty, "source profile was not saved")

    if seed {
        let files = FileManager.default
        require(!files.fileExists(atPath: destination.deletingLastPathComponent().path),
                "the donor test run must start fresh")
        try files.createDirectory(at: destination, withIntermediateDirectories: true)
        try sourceUser.write(to: destinationUser, options: .atomic)
        return
    }

    let previousUser = try Data(contentsOf: destinationUser)
    let previousLocal = try Data(contentsOf: destinationLocal)
    require(!previousUser.isEmpty && !previousLocal.isEmpty, "recipient profile was not saved")
    require(sourceUser != previousUser, "the donor USER must contain a portable change")
    require(sourceLocal != previousLocal, "the donor profile must own distinct LOCAL state")
    try sourceUser.write(to: destinationUser, options: .atomic)
    let retainedLocal = try Data(contentsOf: destinationLocal)
    require(retainedLocal == previousLocal, "USER import changed the recipient LOCAL file")
    print("PASS: imported donor USER with byte-identical recipient LOCAL before model startup")
    fflush(stdout)
}

private func checkpointReceipt(in root: URL, id: UUID) -> URL {
    root.appendingPathComponent("checkpoint-\(id.uuidString)")
}

private func requireSavedCheckpoint(_ token: String?, in root: URL) throws {
    guard let token else { return }
    guard let id = UUID(uuidString: token) else { fatalError("Invalid required checkpoint ID") }
    let receipt = try Data(contentsOf: checkpointReceipt(in: root, id: id))
    require(receipt == Data(id.uuidString.utf8), "Unexpected background checkpoint receipt")
}

private final class MountedScrollCheckpoint {
    private let id: UUID
    private let root: URL
    private let host: IosApplicationHost
    private let suspension = IosSuspensionAssertion()
    private var observers: [NSObjectProtocol] = []
    private var diagnostics: [String] = []
    private var attempt: UUID?
    private var didPost = false
    private var lastPolledState: String?

    init(id: UUID, root: URL, host: IosApplicationHost, mode: String) {
        self.id = id
        self.root = root
        self.host = host
        do {
            try FileManager.default.createDirectory(at: root, withIntermediateDirectories: true)
        } catch {
            fatalError("Could not create the checkpoint diagnostic directory: \(error)")
        }
        record("init mounted-scroll \(mode)")

        let center = NotificationCenter.default
        let transitions: [(Notification.Name, String, Bool)] = [
            (UIApplication.willResignActiveNotification, "UIApplication.willResignActive", false),
            (UIScene.willDeactivateNotification, "UIScene.willDeactivate", false),
            (UIApplication.didEnterBackgroundNotification, "UIApplication.didEnterBackground", false),
            (UIScene.didEnterBackgroundNotification, "UIScene.didEnterBackground", false),
            (UIApplication.didBecomeActiveNotification, "UIApplication.didBecomeActive", true),
            (UIScene.didActivateNotification, "UIScene.didActivate", true),
        ]
        for (name, event, becameActive) in transitions {
            observers.append(center.addObserver(forName: name, object: nil, queue: .main) { [weak self] _ in
                guard let self else { return }
                self.record(event)
                if becameActive {
                    if self.attempt != nil { self.finish("reactivated") }
                } else {
                    self.startAttempt(trigger: event)
                }
            })
        }
    }

    deinit {
        for observer in observers {
            NotificationCenter.default.removeObserver(observer)
        }
    }

    func didMount() { record("mounted") }

    private func stateDescription() -> String {
        let app = UIApplication.shared
        let scenes = app.connectedScenes.map { $0.activationState.rawValue }.sorted()
        let result = host.lastBackgroundSaveExitCode().map { String($0) } ?? "nil"
        return "app=\(app.applicationState.rawValue) scenes=\(scenes) " +
            "host.active=\(host.applicationActive) host.running=\(host.isRunning) save=\(result)"
    }

    private func record(_ event: String) {
        guard diagnostics.count < 48 else { return }
        let uptime = ProcessInfo.processInfo.systemUptime
        diagnostics.append("\(uptime) \(event) \(stateDescription())\n")
        let file = checkpointReceipt(in: root, id: id).appendingPathExtension("log")
        do {
            try Data(diagnostics.joined().utf8).write(to: file, options: .atomic)
        } catch {
            print("Could not write checkpoint diagnostics: \(error)")
            fflush(stdout)
        }
    }

    private func startAttempt(trigger: String) {
        guard !didPost, attempt == nil, host.isRunning else { return }
        let token = UUID()
        attempt = token
        lastPolledState = nil
        record("start \(trigger)")
        suspension.begin()
        poll(token, deadline: ProcessInfo.processInfo.systemUptime + 12)
    }

    private func poll(_ token: UUID, deadline: TimeInterval) {
        guard attempt == token else { return }
        let state = stateDescription()
        if state != lastPolledState {
            lastPolledState = state
            record("poll")
        }
        let status = host.lastBackgroundSaveExitCode()
        if UIApplication.shared.applicationState == .background,
           !host.applicationActive, let status {
            if status == 0 && host.isRunning {
                acknowledgeSave()
                finish(didPost ? "saved" : "receipt-error")
            } else {
                print("iOS mounted scroll background save failed: code \(status), running \(host.isRunning)")
                fflush(stdout)
                finish("save-error")
            }
            return
        }
        guard ProcessInfo.processInfo.systemUptime < deadline else {
            print("iOS mounted scroll timed out waiting for an actual background save")
            fflush(stdout)
            finish("timeout")
            return
        }
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.02) { [weak self] in
            self?.poll(token, deadline: deadline)
        }
    }

    private func acknowledgeSave() {
        let profile = root.appendingPathComponent("profile", isDirectory: true)
        do {
            var sizes: [Int] = []
            for path in ["user.bin", "local/user.bin"] {
                let file = profile.appendingPathComponent(path)
                let attributes = try file.resourceValues(forKeys: [.fileSizeKey])
                let size = attributes.fileSize ?? 0
                require(size > 0, "Empty background store \(path)")
                sizes.append(size)
            }
            try Data(id.uuidString.utf8).write(to: checkpointReceipt(in: root, id: id), options: .atomic)
            record("receipt-written USER=\(sizes[0]) LOCAL=\(sizes[1])")
            let name = "org.apptraverse.WindowCatalog.acceptance.checkpoint." + id.uuidString
            CFNotificationCenterPostNotification(CFNotificationCenterGetDarwinNotifyCenter(),
                CFNotificationName(rawValue: name as CFString), nil, nil, true)
            didPost = true
            print("IOS_MOUNTED_SCROLL_BACKGROUND_SAVED \(id.uuidString)")
        } catch {
            print("Could not record actual background checkpoint: \(error)")
        }
        fflush(stdout)
    }

    private func finish(_ outcome: String) {
        attempt = nil
        record("finish \(outcome)")
        suspension.end()
    }
}

@main
private struct IosAcceptanceApp: App {
    @StateObject private var host: IosApplicationHost
    private let scenario: Acceptance?
    private let checkpoint: MountedScrollCheckpoint?
    init() {
        ATRegisterWindowCatalogIosApplication()
        let arguments = CommandLine.arguments
        let runIDCharacters = CharacterSet(
            charactersIn: "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")
        guard let runID = profileArgument("--run-id", in: arguments),
              !runID.isEmpty, runID.rangeOfCharacter(from: runIDCharacters.inverted) == nil
        else { fatalError("Invalid acceptance run ID") }
        let runs = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
            .appendingPathComponent("WindowCatalogAcceptance", isDirectory: true)
        let root = runs.appendingPathComponent(runID, isDirectory: true)
        let profile = root.appendingPathComponent("profile", isDirectory: true)
        let mountedScroll = arguments.contains("--mounted-scroll")
        let seedFrom = profileArgument("--seed-user-from", in: arguments)
        let importFrom = profileArgument("--import-user-from", in: arguments)
        let requiredCheckpoint = profileArgument("--require-checkpoint", in: arguments)
        let requiredSourceCheckpoint = profileArgument("--require-source-checkpoint", in: arguments)
        if requiredCheckpoint != nil || requiredSourceCheckpoint != nil {
            require(mountedScroll && isMountedScrollRun(runID), "Checkpoint verification requires a mounted scroll run")
        }
        require(seedFrom == nil || importFrom == nil, "expected one USER transfer operation")
        do {
            try requireSavedCheckpoint(requiredCheckpoint, in: root)
            if let sourceRun = seedFrom ?? importFrom {
                require(mountedScroll && isMountedScrollRun(runID) && isMountedScrollRun(sourceRun) &&
                        runID.caseInsensitiveCompare(sourceRun) != .orderedSame,
                        "USER transfer requires two distinct mounted scroll test runs")
                let sourceRoot = runs.appendingPathComponent(sourceRun, isDirectory: true)
                try requireSavedCheckpoint(requiredSourceCheckpoint, in: sourceRoot)
                let source = sourceRoot.appendingPathComponent("profile", isDirectory: true)
                try transferMountedScrollUser(from: source, to: profile, seed: seedFrom != nil)
            } else {
                require(requiredSourceCheckpoint == nil, "Source checkpoint requires a USER transfer")
            }
        } catch {
            fatalError("Could not prepare the mounted scroll test profile: \(error)")
        }
        let application = ATWindowCatalogIosApplication(userDirectory: profile.path)
        let host = IosApplicationHost { delegate in application.makeBridge(delegate) }
        _host = StateObject(wrappedValue: host)
        if let token = profileArgument("--checkpoint-id", in: arguments) {
            guard mountedScroll, isMountedScrollRun(runID), let id = UUID(uuidString: token) else {
                fatalError("A checkpoint ID requires an isolated mounted scroll test run and a UUID")
            }
            let mode = seedFrom != nil ? "donor" : importFrom != nil ? "import" :
                requiredCheckpoint != nil ? "cold" : "fresh"
            checkpoint = MountedScrollCheckpoint(id: id, root: root, host: host, mode: mode)
        } else {
            checkpoint = nil
        }
        // XCTest drives mounted scroll directly through the rendered controls.
        scenario = mountedScroll ? nil : Acceptance(
            root: root, cold: arguments.contains("--cold"),
            osBackground: arguments.contains("--os-background"), host: host)
    }
    var body: some Scene {
        WindowGroup {
            IosApplicationRootView(host: host, usesMaterialAppearance: true)
                .onAppear {
                    checkpoint?.didMount()
                    scenario?.start()
                }
        }
    }
}
