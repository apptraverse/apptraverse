import Foundation
import AppTraverseMacBridge
import SwiftUI

protocol MacUiCommandSink: AnyObject {
    func clickButton(_ token: UInt64)
    func selectListRow(_ row: Int, token: UInt64)
    func activateListRow(_ row: Int, token: UInt64)
    func reportListScrollRowIdentity(_ rowIdentity: UInt64, offsetDip: Int32, token: UInt64)
}

extension ATMacApplicationBridge: MacUiCommandSink {}

final class MacButtonAdapter: ObservableObject, Identifiable {
    let id: UInt64
    weak var commandSink: MacUiCommandSink?
    @Published var title = ""
    @Published var enabled = false
    @Published private(set) var controlID: UInt32 = 0

    init(token: UInt64, commandSink: MacUiCommandSink) {
        id = token
        self.commandSink = commandSink
    }

    func sync(_ state: ATMacButtonState) {
        title = state.title
        enabled = state.isEnabled
        controlID = state.controlID
    }

    func click() {
        guard enabled else { return }
        commandSink?.clickButton(id)
    }

    func disconnect() { commandSink = nil }
}

struct MacListRowSnapshot: Identifiable, Equatable {
    let id: UInt64
    let text: String
}

struct MacListScrollAnchor: Equatable {
    let rowIdentity: UInt64
    let offsetDip: Int32
}

final class MacListAdapter: ObservableObject, Identifiable {
    let id: UInt64
    weak var commandSink: MacUiCommandSink?
    @Published private(set) var rows: [MacListRowSnapshot] = []
    private(set) var rowIdentities: [UInt64] = []
    @Published var selectedRow: Int?
    @Published private(set) var scrollAnchor: MacListScrollAnchor?
    @Published private(set) var controlID: UInt32 = 0

    init(token: UInt64, commandSink: MacUiCommandSink) {
        id = token
        self.commandSink = commandSink
    }

    func sync(_ state: ATMacListState) {
        let snapshot = state.rows.map { MacListRowSnapshot(id: $0.identity, text: $0.text) }
        let anchor = state.restoresScroll
            ? MacListScrollAnchor(rowIdentity: state.scrollRowIdentity, offsetDip: state.scrollOffsetDip)
            : nil
        sync(rows: snapshot, selectedRow: state.selectedRow >= 0 ? state.selectedRow : nil,
             scrollAnchor: anchor)
        if controlID != state.controlID { controlID = state.controlID }
    }

    func sync(rows: [MacListRowSnapshot], selectedRow: Int?,
              scrollAnchor: MacListScrollAnchor? = nil) {
        if self.rows != rows {
            rowIdentities = rows.map(\.id)
            self.rows = rows
        }
        if self.selectedRow != selectedRow { self.selectedRow = selectedRow }
        if self.scrollAnchor != scrollAnchor { self.scrollAnchor = scrollAnchor }
    }

    var selection: Binding<UInt64?> {
        Binding(get: {
            guard let row = self.selectedRow, self.rows.indices.contains(row) else { return nil }
            return self.rows[row].id
        }, set: { identity in
            if let row = self.rows.firstIndex(where: { $0.id == identity }) {
                self.commandSink?.selectListRow(row, token: self.id)
            }
        })
    }

    func activate(_ identity: UInt64) {
        if let row = rows.firstIndex(where: { $0.id == identity }) {
            commandSink?.activateListRow(row, token: id)
        }
    }

    func reportScroll(_ anchor: MacListScrollAnchor) {
        guard scrollAnchor != nil, anchor.offsetDip >= 0,
              rows.contains(where: { $0.id == anchor.rowIdentity }) else { return }
        commandSink?.reportListScrollRowIdentity(anchor.rowIdentity, offsetDip: anchor.offsetDip, token: id)
    }

    func disconnect() { commandSink = nil }
}

struct MacCustomContent: Identifiable {
    let id: UInt64
    let controlID: UInt32
    let overlayControlID: UInt32
    let view: AnyView
}

struct MacWindowSnapshot {
    let state: ATMacWindowState
    let buttons: [MacButtonAdapter]
    let lists: [MacListAdapter]
    let custom: [MacCustomContent]
}

final class MacWindowAdapter: ObservableObject, Identifiable {
    let id: UInt64
    let sceneID: UUID
    var windowState: ATMacWindowState
    var pendingButtons: [MacButtonAdapter] = []
    var pendingLists: [MacListAdapter] = []
    var pendingCustom: [UInt64: MacCustomContent] = [:]
    @Published private(set) var snapshot: MacWindowSnapshot?
    private(set) var clientSize: CGSize?
    var nativeFullscreen = false
    var chromeMeasurement: (height: CGFloat, width: CGFloat, fullscreen: Bool)?
    var contentFitMaximumWidth: CGFloat?
    var fittedContentSize: CGSize?

    var title: String { windowState.title }
    var softenDark: Bool { windowState.softenDark }
    var layout: ATAppleWindowLayout { windowState.layout }
    var buttons: [MacButtonAdapter] { pendingButtons }
    var lists: [MacListAdapter] { pendingLists }

    init(token: UInt64, sceneID: UUID, windowState: ATMacWindowState) {
        id = token
        self.sceneID = sceneID
        self.windowState = windowState
    }

    func observeViewport(_ size: CGSize) { clientSize = size }

    func publish() {
        snapshot = MacWindowSnapshot(state: windowState, buttons: pendingButtons, lists: pendingLists, custom: pendingCustom.values.sorted { $0.controlID < $1.controlID })
    }
}

private struct MacButtonControl: View {
    @ObservedObject var adapter: MacButtonAdapter

    var body: some View {
        Button(action: adapter.click) {
            Text(adapter.title)
                .multilineTextAlignment(.center)
                .frame(maxWidth: .infinity, maxHeight: .infinity)
        }
        .buttonStyle(.bordered)
        .disabled(!adapter.enabled)
        .accessibilityIdentifier("button-\(adapter.id)")
        .layoutValue(key: AppleControlID.self, value: adapter.controlID)
    }
}

private struct MacWindowContextMenu: View {
    let host: MacApplicationHost
    let isPrimary: Bool

    var body: some View {
        if isPrimary {
            ForEach(host.contextMenuItems.indices, id: \.self) { index in
                let item = host.contextMenuItems[index]
                if item.startsSection {
                    Divider()
                    Button(item.title) { host.executeContextMenu(item: index) }
                } else {
                    Toggle(item.title, isOn: Binding(get: { item.isSelected }, set: { _ in
                        host.executeContextMenu(item: index)
                    }))
                }
            }
        }
    }
}

private struct MacListScrollLayout: Equatable {
    let rows: [UInt64]
    let viewport: CGSize
    let typeSize: DynamicTypeSize
}

private struct MacListRowMeasurement: Equatable {
    let layout: MacListScrollLayout
    let frame: CGRect
}

private final class MacListScrollTracking: ObservableObject {
    private struct Restore {
        let reader: ScrollViewProxy
        let row: UInt64
        let offsetDip: Int32
        var started = false
        var adjustedOffset = false
        var retriedAfterLayout = false
    }

    private var layout: MacListScrollLayout?
    private var measuredLayout: MacListScrollLayout?
    private var frames: [UInt64: CGRect] = [:]
    private var lastObservation: MacListScrollAnchor?
    private var pendingRestore: Restore?
    private var settleRestore: Task<Void, Never>?
    private var generation: UInt64 = 0
    private var observationScheduled = false

    func restore(_ reader: ScrollViewProxy, adapter: MacListAdapter,
                 layout: MacListScrollLayout) {
        guard let anchor = adapter.scrollAnchor, let first = layout.rows.first,
              layout.viewport.height > 1 else {
            reset()
            return
        }
        settleRestore?.cancel()
        generation &+= 1
        let request = generation
        self.layout = layout
        observationScheduled = false
        lastObservation = nil
        let hasTarget = layout.rows.contains(anchor.rowIdentity)
        pendingRestore = Restore(reader: reader, row: hasTarget ? anchor.rowIdentity : first,
                                 offsetDip: hasTarget ? anchor.offsetDip : 0)
        DispatchQueue.main.async { [weak self, weak adapter] in
            guard let self, let adapter, self.generation == request,
                  adapter.rowIdentities == layout.rows,
                  var restore = self.pendingRestore else { return }
            restore.started = true
            self.pendingRestore = restore
            self.scroll(restore, to: .top)
            self.scheduleObservation(adapter: adapter, layout: layout)
        }
    }

    func observe(row: UInt64, frame: CGRect?, adapter: MacListAdapter,
                 layout: MacListScrollLayout) {
        guard layout.rows == adapter.rowIdentities else { return }
        if measuredLayout != layout {
            guard frame != nil else { return }
            measuredLayout = layout
            frames.removeAll(keepingCapacity: true)
        }
        frames[row] = frame
        scheduleObservation(adapter: adapter, layout: layout)
    }

    private func scheduleObservation(adapter: MacListAdapter, layout: MacListScrollLayout) {
        guard self.layout == layout, !observationScheduled else { return }
        observationScheduled = true
        let request = generation
        DispatchQueue.main.async { [weak self, weak adapter] in
            guard let self, let adapter, self.generation == request else { return }
            self.observationScheduled = false
            guard adapter.rowIdentities == layout.rows else { return }
            self.consumeObservation(adapter: adapter, layout: layout)
        }
    }

    private func consumeObservation(adapter: MacListAdapter, layout: MacListScrollLayout) {
        let height = layout.viewport.height
        guard measuredLayout == layout, let anchor = topRow(viewportHeight: height) else { return }
        if var restore = pendingRestore {
            guard restore.started else { return }
            if let targetFrame = frames[restore.row], isVisible(targetFrame, viewportHeight: height) {
                if !restore.adjustedOffset, restore.offsetDip > 0, height > targetFrame.height + 1 {
                    restore.adjustedOffset = true
                    pendingRestore = restore
                    let offset = min(CGFloat(restore.offsetDip), max(0, targetFrame.height - 1))
                    // SwiftUI aligns the same unit point in the native row and viewport.
                    scroll(restore, to: UnitPoint(x: 0.5, y: -offset / (height - targetFrame.height)))
                    settleNativeRestore(layout)
                    return
                }
            } else if !restore.retriedAfterLayout {
                // A cold List can register its rows after the first scroll request.
                restore.retriedAfterLayout = true
                pendingRestore = restore
                scroll(restore, to: .top)
            }
            settleNativeRestore(layout)
            return
        }
        guard anchor != lastObservation else { return }
        let previous = lastObservation
        lastObservation = anchor
        if previous != nil { adapter.reportScroll(anchor) }
    }

    private func settleNativeRestore(_ layout: MacListScrollLayout) {
        settleRestore?.cancel()
        let request = generation
        settleRestore = Task { @MainActor [weak self] in
            do { try await Task.sleep(for: .milliseconds(120)) }
            catch { return }
            guard let self, self.generation == request else { return }
            // The native list may finish its layout after scrollTo returns.
            self.lastObservation = self.topRow(viewportHeight: layout.viewport.height)
            self.pendingRestore = nil
        }
    }

    private func scroll(_ restore: Restore, to anchor: UnitPoint) {
        var transaction = Transaction()
        transaction.disablesAnimations = true
        withTransaction(transaction) { restore.reader.scrollTo(restore.row, anchor: anchor) }
    }

    func reset() {
        settleRestore?.cancel()
        settleRestore = nil
        generation &+= 1
        layout = nil
        measuredLayout = nil
        frames = [:]
        lastObservation = nil
        pendingRestore = nil
        observationScheduled = false
    }

    private func isVisible(_ frame: CGRect, viewportHeight: CGFloat) -> Bool {
        !frame.isEmpty && frame.minY.isFinite &&
            frame.maxY > 0.5 && frame.minY < viewportHeight - 0.5
    }

    private func topRow(viewportHeight: CGFloat) -> MacListScrollAnchor? {
        let visible = frames.filter { isVisible($0.value, viewportHeight: viewportHeight) }
        guard let first = visible.min(by: { left, right in
            left.value.minY == right.value.minY ? left.key < right.key : left.value.minY < right.value.minY
        }) else { return nil }
        let offset = min(CGFloat(Int32.max), max(0, -first.value.minY).rounded(.down))
        return MacListScrollAnchor(rowIdentity: first.key, offsetDip: Int32(offset))
    }
}

private struct MacListControl: View {
    @ObservedObject var adapter: MacListAdapter
    let windowMenu: MacWindowContextMenu
    @Environment(\.dynamicTypeSize) private var typeSize
    @StateObject private var scroll = MacListScrollTracking()

    var body: some View {
        Group {
            if adapter.scrollAnchor != nil {
                GeometryReader { viewport in
                    let layout = MacListScrollLayout(rows: adapter.rowIdentities,
                                                     viewport: viewport.size, typeSize: typeSize)
                    ScrollViewReader { reader in
                        list(tracking: layout)
                            .coordinateSpace(name: adapter.id)
                            .onAppear { scroll.restore(reader, adapter: adapter, layout: layout) }
                            .onChange(of: layout) { scroll.restore(reader, adapter: adapter, layout: $0) }
                            .onDisappear(perform: scroll.reset)
                    }
                }
            } else {
                list()
            }
        }
        .overlay(Rectangle().strokeBorder(.secondary, lineWidth: 1).allowsHitTesting(false))
        .layoutValue(key: AppleControlID.self, value: adapter.controlID)
    }

    private func list(tracking layout: MacListScrollLayout? = nil) -> some View {
        List(selection: adapter.selection) {
            ForEach(adapter.rows) { row in
                let label = Text(row.text)
                    .lineLimit(1)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .contentShape(Rectangle())
                    .tag(row.id)
                    .accessibilityIdentifier("list-row-\(row.id)")
                    .accessibilityAction(named: Text("Open")) { adapter.activate(row.id) }
                if let layout {
                    label.listRowBackground(
                        GeometryReader { geometry in
                            let measurement = MacListRowMeasurement(layout: layout,
                                frame: geometry.frame(in: .named(adapter.id)))
                            Color.clear
                                .onAppear {
                                    scroll.observe(row: row.id, frame: measurement.frame,
                                                   adapter: adapter, layout: measurement.layout)
                                }
                                .onChange(of: measurement) {
                                    scroll.observe(row: row.id, frame: $0.frame,
                                                   adapter: adapter, layout: $0.layout)
                                }
                                .onDisappear {
                                    scroll.observe(row: row.id, frame: nil, adapter: adapter, layout: layout)
                                }
                        }
                        .allowsHitTesting(false)
                    )
                } else {
                    label
                }
            }
        }
        .contextMenu(forSelectionType: UInt64.self, menu: { _ in windowMenu }) { selection in
            if let identity = selection.first { adapter.activate(identity) }
        }
        .listStyle(.plain)
        .accessibilityIdentifier("list-\(adapter.id)")
    }
}

private let fullscreenKey = KeyEquivalent("\u{F70E}")

private struct MacWindowContent: View {
    let host: MacApplicationHost
    let adapter: MacWindowAdapter
    let snapshot: MacWindowSnapshot
    @Environment(\.colorSchemeContrast) private var contrast

    private var preferredScheme: ColorScheme? {
        guard contrast != .increased else { return nil }
        switch snapshot.state.theme {
        case 1: return .light
        case 2: return .dark
        default: return nil
        }
    }

    @ViewBuilder
    private func controls(windowMenu: MacWindowContextMenu) -> some View {
        ForEach(snapshot.buttons) { MacButtonControl(adapter: $0) }
        ForEach(snapshot.lists) { MacListControl(adapter: $0, windowMenu: windowMenu) }
        ForEach(snapshot.custom.filter { $0.overlayControlID == 0 }) { item in
            item.view.overlay(alignment: .bottom) {
                ForEach(snapshot.custom.filter { $0.overlayControlID == item.controlID }) { $0.view }
            }.layoutValue(key: AppleControlID.self, value: item.controlID)
        }
    }

    var body: some View {
        let windowMenu = MacWindowContextMenu(host: host, isPrimary: snapshot.state.isPrimary)
        GeometryReader { window in
            VStack(spacing: 0) {
                if let display = snapshot.state.display, window.size.width >= 1 {
                    AppleConstraintLayout(definition: display.toolbarLayout,
                                          viewport: CGSize(width: window.size.width, height: 0)) {
                        Button(display.actionTitle) {
                            host.setFullscreen(!display.isFullscreen, window: adapter.id)
                        }
                        .keyboardShortcut(fullscreenKey, modifiers: [])
                        .accessibilityIdentifier("window-fullscreen")
                        .layoutValue(key: AppleControlID.self, value: display.actionControlID)
                    }
                    .background(GeometryReader { chrome in
                        Color.clear
                            .onAppear {
                                host.observeWindowChrome(chrome.size.height, width: window.size.width,
                                                         fullscreen: display.isFullscreen, adapter: adapter)
                            }
                            .onChange(of: chrome.size.height) {
                                host.observeWindowChrome($0, width: window.size.width,
                                                         fullscreen: display.isFullscreen, adapter: adapter)
                            }
                            .onChange(of: window.size.width) {
                                host.observeWindowChrome(chrome.size.height, width: $0,
                                                         fullscreen: display.isFullscreen, adapter: adapter)
                            }
                            .onChange(of: display.isFullscreen) {
                                host.observeWindowChrome(chrome.size.height, width: window.size.width,
                                                         fullscreen: $0, adapter: adapter)
                            }
                    })
                }
                GeometryReader { geometry in
                    Group {
                        if let width = adapter.contentFitMaximumWidth {
                            AppleConstraintLayout(definition: snapshot.state.layout, fittingWidth: width) {
                                controls(windowMenu: windowMenu)
                            }
                            .fixedSize()
                            .background {
                                GeometryReader { content in
                                    Color.clear
                                        .onAppear { host.observeFittedContent(content.size, adapter: adapter) }
                                        .onChange(of: content.size) { host.observeFittedContent($0, adapter: adapter) }
                                }
                            }
                        } else {
                            ScrollView([.horizontal, .vertical]) {
                                if geometry.size.width >= 1, geometry.size.height >= 1 {
                                    AppleConstraintLayout(definition: snapshot.state.layout, viewport: geometry.size) {
                                        controls(windowMenu: windowMenu)
                                    }
                                }
                            }
                        }
                    }
                    .onAppear { adapter.observeViewport(geometry.size) }
                    .onChange(of: geometry.size) { adapter.observeViewport($0) }
                }
                .contentShape(Rectangle())
                .contextMenu { windowMenu }
            }
        }
        .onExitCommand(perform: snapshot.state.display?.isFullscreen == true ? {
            host.setFullscreen(false, window: adapter.id)
        } : nil)
        .frame(minWidth: 1, minHeight: 1)
        .navigationTitle(snapshot.state.title)
        .background(snapshot.state.softenDark && contrast != .increased ?
                    Color(white: 0.18) : Color.clear)
        .preferredColorScheme(preferredScheme)
    }
}

private struct MacWindowPresentation: View {
    let host: MacApplicationHost
    @ObservedObject var adapter: MacWindowAdapter

    var body: some View {
        if let snapshot = adapter.snapshot {
            MacWindowContent(host: host, adapter: adapter, snapshot: snapshot)
        }
        else { ProgressView() }
    }
}

private struct MacWindowScene: View {
    @ObservedObject var host: MacApplicationHost
    let sceneID: UUID
    @Environment(\.openWindow) private var openWindow

    var body: some View {
        Group {
            if let adapter = host.window(for: sceneID) {
                MacWindowPresentation(host: host, adapter: adapter)
            } else {
                ProgressView()
            }
        }
        .background(MacNativeWindowAttachment(sceneID: sceneID, host: host)
            .frame(width: 0, height: 0))
        .onAppear {
            DispatchQueue.main.async {
                host.sceneAppeared(sceneID) {
                    openWindow(id: MacApplicationScenes.windowGroupID, value: $0)
                }
            }
        }
    }
}

private struct MacApplicationCommands: Commands {
    @ObservedObject var host: MacApplicationHost

    var body: some Commands {
        CommandGroup(replacing: .newItem) {}
        CommandGroup(replacing: .appTermination) {
            Button("Quit AppTraverse", action: host.requestStop)
                .keyboardShortcut("q", modifiers: .command)
        }
        CommandGroup(after: .appSettings) {
            if host.primaryWindowIsKey {
                ForEach(host.menuGroups.indices, id: \.self) { groupIndex in
                    let group = host.menuGroups[groupIndex]
                    Menu(group.title.replacingOccurrences(of: "&", with: "")) {
                        ForEach(group.items.indices, id: \.self) { itemIndex in
                            let item = group.items[itemIndex]
                            Toggle(item.title, isOn: Binding(get: { item.isSelected }, set: { _ in
                                guard host.primaryWindowIsKey else { return }
                                host.executeMenu(group: groupIndex, item: itemIndex)
                            }))
                        }
                    }
                }
            }
        }
    }
}

/// The SwiftUI scene and commands shared by AppTraverse desktop applications.
public struct MacApplicationScenes: Scene {
    fileprivate static let windowGroupID = "apptraverse-window"
    @ObservedObject private var host: MacApplicationHost

    public init(host: MacApplicationHost) {
        self.host = host
        MacNativeWindows.disableTabbing()
    }

    public var body: some Scene {
        WindowGroup("AppTraverse", id: Self.windowGroupID, for: UUID.self) { $sceneID in
            MacWindowScene(host: host, sceneID: sceneID)
        } defaultValue: {
            host.primarySceneID
        }
        .defaultSize(width: 680, height: 500)
        .windowResizability(.contentSize)
        .commands { MacApplicationCommands(host: host) }
    }
}

/// Embed a single-window model session in an application's own SwiftUI scene.
public struct MacApplicationRootView: View {
    private let host: MacApplicationHost
    public init(host: MacApplicationHost) { self.host = host }
    public var body: some View { MacWindowScene(host: host, sceneID: host.primarySceneID) }
}

public final class MacApplicationHost: NSObject, ObservableObject, ATMacApplicationBridgeDelegate {
    private let bridgeFactory: (ATMacApplicationBridgeDelegate) -> ATMacApplicationBridge
    // Stable primary scene. Child mount IDs are per-session capabilities so
    // SwiftUI restoration cannot reopen a stale presenter from another run.
    let primarySceneID = UUID(uuid: (0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0))
    private(set) var bridge: ATMacApplicationBridge?
    @Published private(set) var windows: [UInt64: MacWindowAdapter] = [:]
    @Published private(set) var menuGroups: [ATMacMenuGroupState] = []
    @Published private(set) var primaryWindowIsKey = false
    @Published private(set) var contextMenuItems: [ATMacMenuItemState] = []
    private(set) var buttons: [UInt64: MacButtonAdapter] = [:]
    private(set) var lists: [UInt64: MacListAdapter] = [:]
    let nativeWindows = MacNativeWindows()
    private var boundScenes = Set<UUID>()
    private var pendingFrames = Set<UInt64>()
    private var openingScenes = Set<UUID>()
    private var openScene: ((UUID) -> Void)?
    private var pendingPresentations: [(id: UUID, activate: Bool)] = []
    private var hiddenScenes = Set<UUID>()
    private var didSchedulePresentations = false
    private var terminating = false
    var onFinished: (Int32) -> Void = { exit($0) }
    public var sessionDidFinish: ((Int32) -> Void)?
    public var willStopSession: (() -> Void)?
    public var nativeWindowDidBind: ((UInt64, NSWindow) -> Void)?

    public func setCustomContent(token: UInt64, parent: UInt64, order: UInt32,
                                 view: AnyView, overlayControl: UInt32 = 0) {
        windows[parent]!.pendingCustom[token] = MacCustomContent(
            id: token, controlID: order, overlayControlID: overlayControl, view: view)
    }

    public func setWindowContentFit(maximumWidth: CGFloat, token: UInt64) {
        precondition(maximumWidth.isFinite && maximumWidth > 0)
        windows[token]!.contentFitMaximumWidth = maximumWidth
    }
    public func removeCustomContent(token: UInt64, parent: UInt64) {
        windows[parent]!.pendingCustom.removeValue(forKey: token)
    }
    public func activateWindows() {
        for adapter in windows.values { present(adapter.sceneID, activate: true) }
    }

    public func nativeWindow(for token: UInt64) -> NSWindow? {
        windows[token].flatMap { nativeWindows[$0.sceneID] }
    }

    public func setWindowVisible(_ visible: Bool, token: UInt64, activate: Bool = false) {
        guard let adapter = windows[token], !terminating else { return }
        let id = adapter.sceneID
        if visible {
            hiddenScenes.remove(id)
            if activate || nativeWindows[id]?.isVisible != true {
                present(id, activate: activate)
            }
        } else {
            hiddenScenes.insert(id)
            pendingPresentations.removeAll { $0.id == id }
            nativeWindows[id]?.orderOut(nil)
        }
    }

    public init(bridgeFactory: @escaping
        (ATMacApplicationBridgeDelegate) -> ATMacApplicationBridge) {
        self.bridgeFactory = bridgeFactory
    }

    deinit { bridge?.requestStop() }

    func window(for id: UUID) -> MacWindowAdapter? {
        windows.values.first { $0.sceneID == id }
    }

    func sceneAppeared(_ id: UUID, open: @escaping (UUID) -> Void) {
        guard !terminating else { return }
        openScene = open
        schedulePresentations()
        if id == primarySceneID {
            if bridge == nil {
                bridge = bridgeFactory(self)
                bridge!.start()
                nativeWindows.observeEnvironment { [weak self] in self?.bridge?.observeSystemEnvironment() }
            }
        } else if window(for: id) == nil {
            // A restored scene from another run cannot address this model.
            if nativeWindows[primarySceneID] == nil { open(primarySceneID) }
            nativeWindows.close(id)
        }
    }

    func nativeWindowAttached(_ id: UUID, _ native: MacNativeWindowHandle) {
        // A restored duplicate scene cannot claim an already bound capability.
        if let existing = nativeWindows[id], existing !== native {
            DispatchQueue.main.async {native.close()}
            return
        }
        nativeWindows[id] = native
        openingScenes.remove(id)
        if id != primarySceneID && window(for: id) == nil {
            nativeWindows.close(id)
            return
        }
        bindNativeWindow(id)
        schedulePresentations()
    }

    private func bindNativeWindow(_ id: UUID) {
        guard let native = nativeWindows[id], let adapter = window(for: id),
              let snapshot = adapter.snapshot, let bridge else { return }
        // Wait for SwiftUI to measure window chrome and fitted content before
        // applying the initial native frame.
        if snapshot.state.display != nil && adapter.chromeMeasurement == nil { return }
        if adapter.contentFitMaximumWidth != nil && adapter.fittedContentSize == nil { return }
        if boundScenes.insert(id).inserted {
            bridge.bindNativeWindow(native, token: adapter.id,
                                    chromeHeight: Double(adapter.chromeMeasurement?.height ?? 0))
            if hiddenScenes.contains(id) { native.orderOut(nil) }
            nativeWindowDidBind?(adapter.id, native)
        }
        if pendingFrames.remove(adapter.id) != nil { bridge.applyRequestedNativeFrame(adapter.id) }
        if let display = snapshot.state.display {
            bridge.applyWindowFullscreen(display.isFullscreen, token: adapter.id)
            if let chrome = adapter.chromeMeasurement, chrome.fullscreen == display.isFullscreen {
                // A measurement can arrive before the native transition. Replay
                // that observation after it, even when its height is unchanged.
                bridge.observeWindowChromeHeight(Double(chrome.height), width: Double(chrome.width), token: adapter.id,
                                                 fullscreen: chrome.fullscreen)
            }
        }
        if let size = adapter.fittedContentSize { bridge.fitNativeWindowContent(size, token: adapter.id) }
    }

    func observeFittedContent(_ size: CGSize, adapter: MacWindowAdapter) {
        guard size.width.isFinite, size.height.isFinite, size.width > 0, size.height > 0 else { return }
        // Moving the native frame can synchronously lay out SwiftUI again.
        DispatchQueue.main.async { [weak self, weak adapter] in
            guard let self, let adapter, !self.terminating, self.windows[adapter.id] === adapter,
                  adapter.fittedContentSize != size else { return }
            adapter.fittedContentSize = size
            self.bindNativeWindow(adapter.sceneID)
            self.schedulePresentations()
        }
    }

    func observeWindowChrome(_ height: CGFloat, width: CGFloat, fullscreen: Bool, adapter: MacWindowAdapter) {
        guard height.isFinite, height > 0, width.isFinite, width >= 1 else { return }
        // Geometry callbacks can outlive a closed scene. Recheck the adapter
        // and presentation after leaving SwiftUI's current layout pass.
        DispatchQueue.main.async { [weak self, weak adapter] in
            guard let self, let adapter, !self.terminating,
                  self.windows[adapter.id] === adapter,
                  adapter.snapshot?.state.display?.isFullscreen == fullscreen else { return }
            adapter.chromeMeasurement = (height, width, fullscreen)
            if self.boundScenes.contains(adapter.sceneID) {
                self.bridge?.observeWindowChromeHeight(Double(height), width: Double(width), token: adapter.id,
                                                       fullscreen: fullscreen)
            } else {
                self.bindNativeWindow(adapter.sceneID)
                self.schedulePresentations()
            }
        }
    }

    func nativeWindowClosed(_ id: UUID, _ native: MacNativeWindowHandle) {
        guard nativeWindows[id] === native else { return }
        nativeWindowResignedKey(id, native)
        if !terminating, let adapter = window(for: id), let bridge {
            if bridge.requestCloseWindow(adapter.id) { terminating = true; willStopSession?() }
        } else if id == primarySceneID {
            requestStop()
        }
        nativeWindows[id] = nil
        boundScenes.remove(id)
        openingScenes.remove(id)
    }

    func nativeWindowFocused(_ id: UUID, _ native: MacNativeWindowHandle) {
        guard !terminating, nativeWindows[id] === native else { return }
        // The menu follows native focus even while model presentations settle.
        let isPrimary = id == primarySceneID
        if primaryWindowIsKey != isPrimary { primaryWindowIsKey = isPrimary }
        guard pendingPresentations.isEmpty, let adapter = window(for: id) else { return }
        bridge?.activateWindow(adapter.id)
    }

    func nativeWindowResignedKey(_ id: UUID, _ native: MacNativeWindowHandle) {
        guard primaryWindowIsKey, id == primarySceneID, nativeWindows[id] === native else { return }
        primaryWindowIsKey = false
    }

    func nativeWindowChanged(_ id: UUID, _ native: MacNativeWindowHandle, commit: Bool) {
        guard !terminating, nativeWindows[id] === native,
              let adapter = window(for: id) else { return }
        bridge?.observeNativeWindow(adapter.id, commit: commit)
    }

    func nativeWindowWillMove(_ id: UUID, _ native: MacNativeWindowHandle) {
        guard !terminating, nativeWindows[id] === native,
              let adapter = window(for: id) else { return }
        bridge?.beginNativeWindowMove(adapter.id)
    }

    func nativeWindowInteractionFinished(_ id: UUID, _ native: MacNativeWindowHandle, commit: Bool) {
        guard !terminating, nativeWindows[id] === native,
              let adapter = window(for: id) else { return }
        bridge?.finishNativeWindowInteraction(adapter.id, commit: commit)
        bindNativeWindow(id)
    }

    func nativeFullscreenWillChange(_ id: UUID, _ native: MacNativeWindowHandle, fullscreen: Bool) {
        guard !terminating, nativeWindows[id] === native, let adapter = window(for: id) else { return }
        bridge?.nativeFullscreenWillChange(fullscreen, token: adapter.id)
    }

    func nativeFullscreenDidChange(_ id: UUID, _ native: MacNativeWindowHandle) {
        DispatchQueue.main.async { [weak self, weak native] in
            guard let self, let native, !self.terminating, self.nativeWindows[id] === native,
                  let adapter = self.window(for: id) else { return }
            adapter.nativeFullscreen = native.styleMask.contains(.fullScreen)
            self.bridge?.nativeFullscreenDidChange(adapter.id)
            self.bridge?.observeSystemEnvironment()
            self.nativeWindowInteractionFinished(id, native, commit: false)
            for adapter in self.windows.values { self.bindNativeWindow(adapter.sceneID) }
        }
    }

    public func requestStop() {
        guard !terminating else { return }
        terminating = true
        willStopSession?()
        // An embedding application can close a session before its scene mounts.
        // Run its ordinary model teardown and persistence even in that state.
        if bridge == nil {bridge = bridgeFactory(self);bridge!.start()}
        bridge!.requestStop()
    }

    func executeMenu(group: Int, item: Int) {
        guard !terminating, menuGroups.indices.contains(group),
              menuGroups[group].items.indices.contains(item) else { return }
        bridge?.executeMenuGroup(UInt(group), item: UInt(item))
    }

    func executeContextMenu(item: Int) {
        guard !terminating, contextMenuItems.indices.contains(item) else { return }
        bridge?.executeContextMenuItem(UInt(item))
    }

    func setFullscreen(_ fullscreen: Bool, window token: UInt64) {
        guard !terminating, let window = windows[token], boundScenes.contains(window.sceneID) else { return }
        bridge?.submitWindowFullscreen(fullscreen, token: token)
    }

    private func present(_ id: UUID, activate: Bool) {
        guard !hiddenScenes.contains(id) else { return }
        pendingPresentations.append((id, activate))
        schedulePresentations()
    }

    private func schedulePresentations() {
        guard !didSchedulePresentations, !pendingPresentations.isEmpty else { return }
        didSchedulePresentations = true
        DispatchQueue.main.async { [weak self] in
            guard let self else { return }
            self.didSchedulePresentations = false
            guard !self.terminating else { return }
            self.pendingPresentations.removeAll { self.window(for: $0.id) == nil }
            guard let open = self.openScene else { return }
            for request in self.pendingPresentations where self.nativeWindows[request.id] == nil {
                if self.openingScenes.insert(request.id).inserted { open(request.id) }
            }
            // SwiftUI creates scenes asynchronously. Apply the model's desktop
            // order as a batch so a late window cannot steal cold-start focus.
            guard self.pendingPresentations.allSatisfy({ self.boundScenes.contains($0.id) }) else { return }
            let requests = self.pendingPresentations
            self.pendingPresentations.removeAll()
            for request in requests {
                if let native = self.nativeWindows[request.id] {
                    self.nativeWindows.raise(native, activate: request.activate)
                }
            }
            if let key = requests.last(where: { self.nativeWindows[$0.id]?.isKeyWindow == true }),
               let native = self.nativeWindows[key.id] {
                self.nativeWindowFocused(key.id, native)
            }
        }
    }

    public func bridge(_ bridge: ATMacApplicationBridge, loadWindow token: UInt64) {
        let state = bridge.windowState(token)
        let id = state.isPrimary ? primarySceneID : UUID()
        let adapter = MacWindowAdapter(token: token, sceneID: id, windowState: state)
        windows[token] = adapter
        if id != primarySceneID { present(id, activate: false) }
    }

    public func bridge(_ bridge: ATMacApplicationBridge, syncWindow token: UInt64) {
        windows[token]!.windowState = bridge.windowState(token)
    }

    public func bridge(_ bridge: ATMacApplicationBridge, applyWindowFrame token: UInt64) {
        pendingFrames.insert(token)
    }

    public func bridge(_ bridge: ATMacApplicationBridge,
                       orderWindowFront token: UInt64, activate: Bool) {
        present(windows[token]!.sceneID, activate: activate)
    }

    public func orderedWindowTokens() -> [NSNumber] {
        nativeWindows.orderedSceneIDs(windows.values.map(\.sceneID)).map {
            NSNumber(value: window(for: $0)!.id)
        }
    }

    public func bridge(_ bridge: ATMacApplicationBridge, unloadWindow token: UInt64) {
        let adapter = windows.removeValue(forKey: token)!
        if let native = nativeWindows[adapter.sceneID] {
            nativeWindowResignedKey(adapter.sceneID, native)
        }
        pendingFrames.remove(token)
        boundScenes.remove(adapter.sceneID)
        hiddenScenes.remove(adapter.sceneID)
        openingScenes.remove(adapter.sceneID)
        schedulePresentations()
        if adapter.sceneID != primarySceneID { nativeWindows.close(adapter.sceneID) }
    }

    public func bridge(_ bridge: ATMacApplicationBridge, loadButton token: UInt64) {
        let state = bridge.buttonState(token)
        let adapter = MacButtonAdapter(token: token, commandSink: bridge)
        adapter.sync(state)
        buttons[token] = adapter
        windows[state.parentToken]!.pendingButtons.append(adapter)
    }

    public func bridge(_ bridge: ATMacApplicationBridge, syncButton token: UInt64) {
        buttons[token]!.sync(bridge.buttonState(token))
    }

    public func bridge(_ bridge: ATMacApplicationBridge, unloadButton token: UInt64) {
        let adapter = buttons.removeValue(forKey: token)!
        adapter.disconnect()
        for window in windows.values { window.pendingButtons.removeAll { $0 === adapter } }
    }

    public func bridge(_ bridge: ATMacApplicationBridge, loadList token: UInt64) {
        let state = bridge.listState(token)
        let adapter = MacListAdapter(token: token, commandSink: bridge)
        adapter.sync(state)
        lists[token] = adapter
        windows[state.parentToken]!.pendingLists.append(adapter)
    }

    public func bridge(_ bridge: ATMacApplicationBridge, syncList token: UInt64) {
        lists[token]!.sync(bridge.listState(token))
    }

    public func bridge(_ bridge: ATMacApplicationBridge, unloadList token: UInt64) {
        let adapter = lists.removeValue(forKey: token)!
        adapter.disconnect()
        for window in windows.values { window.pendingLists.removeAll { $0 === adapter } }
    }

    public func bridge(_ bridge: ATMacApplicationBridge, syncMenu groups: [ATMacMenuGroupState]) {
        menuGroups = groups
    }

    public func bridge(_ bridge: ATMacApplicationBridge, syncContextMenu items: [ATMacMenuItemState]) {
        contextMenuItems = items
    }

    public func bridgeDidFinishPublication(_ bridge: ATMacApplicationBridge) {
        // Loading the window precedes loading its controls. AppKit frame changes
        // can lay out SwiftUI synchronously, so bind only after the whole graph.
        for adapter in windows.values { adapter.publish() }
        for adapter in windows.values { bindNativeWindow(adapter.sceneID) }
        schedulePresentations()
    }

    public func bridgeModelDidFinish(_ bridge: ATMacApplicationBridge) {
        if !terminating {willStopSession?()}
        terminating = true
        let status = Int32(bridge.finishTeardown())
        self.bridge = nil
        openScene = nil
        boundScenes.removeAll()
        if let finish = sessionDidFinish { finish(status) } else { onFinished(status) }
    }
}
