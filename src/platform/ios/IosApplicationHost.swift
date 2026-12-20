import AppTraverseIosBridge
import Foundation
import SwiftUI

protocol IosUiCommandSink: AnyObject {
    func clickButton(_ token: UInt64)
    func selectListRow(_ row: Int, token: UInt64)
    func activateListRow(_ row: Int, token: UInt64)
    func reportListScrollRowIdentity(_ identity: UInt64, offsetDip: Int32, token: UInt64)
}

extension ATIosApplicationBridge: IosUiCommandSink {}

struct IosListRowSnapshot: Identifiable, Equatable {
    let id: UInt64
    let text: String
}

public typealias IosButtonContent = (String, @escaping () -> Void) -> AnyView

struct IosListScrollAnchor: Equatable {
    let rowIdentity: UInt64
    let offsetDip: Int32
}

final class IosButtonAdapter: ObservableObject, Identifiable {
    let id: UInt64
    let contentBuilder: IosButtonContent?
    weak var commandSink: IosUiCommandSink?
    @Published private(set) var title = ""
    @Published private(set) var enabled = false
    private(set) var controlID: UInt32 = 0

    init(token: UInt64, commandSink: IosUiCommandSink, contentBuilder: IosButtonContent? = nil) {
        id = token
        self.commandSink = commandSink
        self.contentBuilder = contentBuilder
    }

    func sync(_ state: ATIosButtonState) {
        controlID = state.controlID
        title = state.title
        enabled = state.isEnabled
    }

    func click() {
        if enabled { commandSink?.clickButton(id) }
    }

    func disconnect() { commandSink = nil }
}

final class IosListAdapter: ObservableObject, Identifiable {
    let id: UInt64
    weak var commandSink: IosUiCommandSink?
    @Published var rows: [IosListRowSnapshot] = []
    @Published private(set) var selectedRow: Int?
    @Published private(set) var scrollAnchor: IosListScrollAnchor?
    private(set) var controlID: UInt32 = 0
    private var pendingScroll: IosListScrollAnchor?
    private var lastReportedScroll: IosListScrollAnchor?
    private var scrollReport: Task<Void, Never>?

    init(token: UInt64, commandSink: IosUiCommandSink) {
        id = token
        self.commandSink = commandSink
    }

    func sync(_ state: ATIosListState) {
        controlID = state.controlID
        sync(rows: state.rows.map { IosListRowSnapshot(id: $0.identity, text: $0.text) },
             selectedRow: state.selectedRow >= 0 ? state.selectedRow : nil,
             scrollAnchor: state.restoresScroll
                ? IosListScrollAnchor(rowIdentity: state.scrollRowIdentity, offsetDip: state.scrollOffsetDip)
                : nil)
    }

    func sync(rows: [IosListRowSnapshot], selectedRow: Int?, scrollAnchor: IosListScrollAnchor?) {
        if self.rows != rows { self.rows = rows }
        if self.selectedRow != selectedRow { self.selectedRow = selectedRow }
        if self.scrollAnchor != scrollAnchor { self.scrollAnchor = scrollAnchor }
    }

    var selectedIdentity: UInt64? {
        guard let row = selectedRow, rows.indices.contains(row) else { return nil }
        return rows[row].id
    }

    var anchorForRestoration: IosListScrollAnchor? {
        if let observed = pendingScroll ?? lastReportedScroll,
           rows.contains(where: { $0.id == observed.rowIdentity }) {
            return observed
        }
        return scrollAnchor
    }

    func select(_ identity: UInt64) {
        if let row = rows.firstIndex(where: { $0.id == identity }) {
            commandSink?.selectListRow(row, token: id)
        }
    }

    func activate(_ identity: UInt64) {
        if let row = rows.firstIndex(where: { $0.id == identity }) {
            commandSink?.activateListRow(row, token: id)
        }
    }

    func recordScroll(_ anchor: IosListScrollAnchor) {
        guard commandSink != nil, scrollAnchor != nil, anchor != pendingScroll,
              anchor.rowIdentity != 0, anchor.offsetDip >= 0,
              rows.contains(where: { $0.id == anchor.rowIdentity }) else { return }
        pendingScroll = anchor
        scrollReport?.cancel()
        scrollReport = Task { @MainActor [weak self] in
            do { try await Task.sleep(for: .milliseconds(120)) }
            catch { return }
            self?.flushScrollObservation()
        }
    }

    func flushScrollObservation() {
        scrollReport?.cancel()
        scrollReport = nil
        guard let anchor = pendingScroll else { return }
        pendingScroll = nil
        guard let commandSink, let scrollAnchor,
              anchor != (lastReportedScroll ?? scrollAnchor),
              rows.contains(where: { $0.id == anchor.rowIdentity }) else { return }
        lastReportedScroll = anchor
        commandSink.reportListScrollRowIdentity(anchor.rowIdentity, offsetDip: anchor.offsetDip, token: id)
    }

    func disconnect() {
        commandSink = nil
        scrollReport?.cancel()
        scrollReport = nil
        pendingScroll = nil
    }
}

struct IosWindowSnapshot {
    let state: ATIosWindowState
    let buttons: [IosButtonAdapter]
    let lists: [IosListAdapter]
    let custom: [IosCustomContent]
}

struct IosCustomContent: Identifiable {
    let id: UInt64
    let controlID: UInt32
    let overlayControlID: UInt32
    let view: AnyView
}

final class IosWindowSceneModel: ObservableObject, Identifiable {
    let id: UInt64
    let identity: UInt64
    var state: ATIosWindowState
    var buttons: [IosButtonAdapter] = []
    var lists: [IosListAdapter] = []
    var pendingCustom: [UInt64: IosCustomContent] = [:]
    @Published private(set) var snapshot: IosWindowSnapshot?

    init(token: UInt64, state: ATIosWindowState) {
        id = token
        identity = state.identity
        self.state = state
    }

    var title: String { state.title }

    func publish() {
        snapshot = IosWindowSnapshot(state: state, buttons: buttons, lists: lists,
            custom: pendingCustom.values.sorted { ($0.controlID, $0.id) < ($1.controlID, $1.id) })
    }
}

private struct MaterialAppearanceKey: EnvironmentKey {
    static let defaultValue = false
}

private extension EnvironmentValues {
    var materialAppearance: Bool {
        get { self[MaterialAppearanceKey.self] }
        set { self[MaterialAppearanceKey.self] = newValue }
    }
}

private struct IosMaterialPalette {
    let dark: Bool

    var surface: Color { Color(white: dark ? 0.15 : 0.98) }
    var bar: Color { Color(white: dark ? 0.13 : 0.96) }
    var accent: Color {
        dark ? Color(red: 0.50, green: 0.80, blue: 0.77)
             : Color(red: 0, green: 0.45, blue: 0.40)
    }
}

private struct IosMaterialButtonStyle: ButtonStyle {
    @Environment(\.isEnabled) private var enabled
    @Environment(\.colorScheme) private var scheme
    @Environment(\.colorSchemeContrast) private var contrast

    func makeBody(configuration: Configuration) -> some View {
        let dark = scheme == .dark
        let fill = dark ? Color(white: 0.35) : Color(red: 0.84, green: 0.84, blue: 0.84)
        let shape = RoundedRectangle(cornerRadius: 3)
        configuration.label
            .font(.subheadline.weight(.medium))
            .padding(.horizontal, 8)
            .foregroundStyle(enabled ? Color.primary : Color.secondary)
            .background {
                shape.fill(fill.opacity(enabled ? (configuration.isPressed ? 0.7 : 1) : 0.35))
                    .shadow(color: enabled ? .black.opacity(0.22) : .clear,
                            radius: configuration.isPressed ? 0 : 1, y: 1)
            }
            .overlay { if contrast == .increased { shape.strokeBorder(.primary) } }
            .padding(.vertical, 3)
    }
}

private struct IosButtonControl: View {
    @ObservedObject var adapter: IosButtonAdapter
    @Environment(\.materialAppearance) private var material

    private var button: some View {
        Button(action: adapter.click) {
            Text(adapter.title)
                .textCase(material ? .uppercase : nil)
                .multilineTextAlignment(.center)
                .frame(maxWidth: .infinity, minHeight: 44, maxHeight: .infinity)
        }
        .accessibilityLabel(Text(adapter.title))
    }

    var body: some View {
        Group {
            if let builder = adapter.contentBuilder { builder(adapter.title, adapter.click) }
            else if material { button.buttonStyle(IosMaterialButtonStyle()) }
            else { button.buttonStyle(.bordered) }
        }
        .disabled(!adapter.enabled)
        .accessibilityIdentifier("button-\(adapter.id)")
        .layoutValue(key: AppleControlID.self, value: adapter.controlID)
    }
}

private struct IosListControl: View {
    @ObservedObject var adapter: IosListAdapter
    @Environment(\.materialAppearance) private var material

    private func rowContent(_ row: IosListRowSnapshot) -> some View {
        let selected = adapter.selectedIdentity == row.id
        return Text(row.text)
            .font(material ? .body.weight(selected ? .semibold : .regular) : .body)
            .frame(maxWidth: .infinity, minHeight: 44, alignment: .leading)
            .contentShape(Rectangle())
            .gesture(TapGesture(count: 2).exclusively(before: TapGesture()).onEnded { tap in
                switch tap {
                case .first: adapter.activate(row.id)
                case .second: adapter.select(row.id)
                }
            })
            .accessibilityAddTraits(selected ? [.isButton, .isSelected] : .isButton)
            .accessibilityAction { adapter.select(row.id) }
            .accessibilityIdentifier("row-\(row.id)")
    }

    private func rowBackground(_ row: IosListRowSnapshot) -> Color {
        adapter.selectedIdentity == row.id ? Color.accentColor.opacity(0.17) : .clear
    }

    var body: some View {
        Group {
            if adapter.scrollAnchor != nil {
                IosRestorableList(adapter: adapter) { row in
                    rowContent(row)
                        .padding(.horizontal, 12)
                        .background(rowBackground(row))
                        .overlay(alignment: .bottom) {
                            if !material && row.id != adapter.rows.last?.id {
                                Divider().padding(.leading, 12)
                            }
                        }
                }
            } else {
                List(adapter.rows) { row in
                    rowContent(row)
                        .listRowInsets(EdgeInsets(top: 0, leading: 12, bottom: 0, trailing: 12))
                        .listRowSeparator(material ? .hidden : .automatic)
                        .listRowBackground(rowBackground(row))
                }
                .listStyle(.plain)
                .scrollContentBackground(.hidden)
            }
        }
        .overlay {
            if !material { Rectangle().strokeBorder(.secondary, lineWidth: 1).allowsHitTesting(false) }
        }
        .accessibilityIdentifier("list-\(adapter.id)")
        .layoutValue(key: AppleControlID.self, value: adapter.controlID)
    }
}

private struct IosListScrollGeometry: Equatable {
    var rows: [UInt64: CGRect] = [:]
    var offsetMarker: UInt64? = nil
}

private struct IosListScrollGeometryKey: PreferenceKey {
    static let defaultValue = IosListScrollGeometry()

    static func reduce(value: inout IosListScrollGeometry, nextValue: () -> IosListScrollGeometry) {
        let next = nextValue()
        value.rows.merge(next.rows) { _, new in new }
        if let marker = next.offsetMarker { value.offsetMarker = marker }
    }
}

private struct IosListScrollContext: Equatable {
    let rows: [IosListRowSnapshot]
    let size: CGSize
    let textSize: DynamicTypeSize
}

private struct IosListOffsetMarker: Hashable {
    let rowIdentity: UInt64
}

private struct IosRestorableList<RowContent: View>: View {
    @ObservedObject var adapter: IosListAdapter
    @Environment(\.dynamicTypeSize) private var textSize
    @State private var offsetMarker: IosListScrollAnchor?
    @State private var waitingForOffset = false
    @State private var restoring = true
    @State private var restoreRequest = 0
    @State private var restoreContext: IosListScrollContext?
    @State private var lastVisibleAnchor: IosListScrollAnchor?
    @State private var settleRestore: Task<Void, Never>?
    let rowContent: (IosListRowSnapshot) -> RowContent

    init(adapter: IosListAdapter, @ViewBuilder rowContent: @escaping (IosListRowSnapshot) -> RowContent) {
        self.adapter = adapter
        self.rowContent = rowContent
    }

    private var coordinateSpace: String { "list-scroll-\(adapter.id)" }

    private func reportAfterRestore() {
        guard !waitingForOffset else { return }
        settleRestore?.cancel()
        settleRestore = Task { @MainActor in
            do { try await Task.sleep(for: .milliseconds(120)) }
            catch { return }
            restoring = false
        }
    }

    private func restore(_ reader: ScrollViewProxy, context: IosListScrollContext) {
        settleRestore?.cancel()
        restoring = true
        waitingForOffset = false
        offsetMarker = nil
        restoreContext = context
        lastVisibleAnchor = nil
        restoreRequest += 1
        let request = restoreRequest
        DispatchQueue.main.async {
            guard restoreRequest == request else { return }
            if let anchor = adapter.anchorForRestoration,
               adapter.rows.contains(where: { $0.id == anchor.rowIdentity }) {
                if anchor.offsetDip > 0 {
                    offsetMarker = anchor
                    waitingForOffset = true
                }
                reader.scrollTo(anchor.rowIdentity, anchor: .top)
            } else if let first = adapter.rows.first {
                // A USER transfer may leave the receiver's LOCAL row absent.
                reader.scrollTo(first.id, anchor: .top)
            }
            reportAfterRestore()
        }
    }

    private func observe(_ geometry: IosListScrollGeometry,
                         context: IosListScrollContext, reader: ScrollViewProxy) {
        let height = context.size.height
        guard restoreContext == context, height > 0 else { return }
        let top = geometry.rows
            .filter { $0.value.maxY > 0 && $0.value.minY < height }
            .min { $0.value.minY < $1.value.minY }
        let visibleAnchor = top.flatMap { row -> IosListScrollAnchor? in
            guard row.value.minY.isFinite else { return nil }
            let points = min(CGFloat(Int32.max), max(0, -row.value.minY).rounded(.down))
            return IosListScrollAnchor(rowIdentity: row.key, offsetDip: Int32(points))
        }
        let previousAnchor = lastVisibleAnchor
        lastVisibleAnchor = visibleAnchor
        if waitingForOffset, let marker = offsetMarker {
            if let first = adapter.rows.first.flatMap({ geometry.rows[$0.id] }),
               let last = adapter.rows.last.flatMap({ geometry.rows[$0.id] }),
               last.maxY - first.minY <= height {
                // An enlarged viewport may fit all rows from a saved profile.
                waitingForOffset = false
                offsetMarker = nil
            } else if geometry.offsetMarker == marker.rowIdentity {
                waitingForOffset = false
                let request = restoreRequest
                DispatchQueue.main.async {
                    guard restoreRequest == request else { return }
                    reader.scrollTo(IosListOffsetMarker(rowIdentity: marker.rowIdentity), anchor: .top)
                    reportAfterRestore()
                }
                return
            }
        }
        if restoring {
            reportAfterRestore()
            return
        }
        if let previousAnchor, let visibleAnchor, previousAnchor != visibleAnchor {
            adapter.recordScroll(visibleAnchor)
        }
    }

    @ViewBuilder
    private func measurement(for row: IosListRowSnapshot) -> some View {
        GeometryReader { item in
            Color.clear.preference(key: IosListScrollGeometryKey.self,
                value: IosListScrollGeometry(rows: [row.id: item.frame(in: .named(coordinateSpace))]))
            if let marker = offsetMarker, marker.rowIdentity == row.id {
                // The marker lives inside the row and is mounted only after the
                // lazy stack has resolved the first, row-level scroll request.
                VStack(spacing: 0) {
                    Color.clear.frame(height: min(CGFloat(marker.offsetDip), max(0, item.size.height - 1)))
                    Color.clear.frame(width: 1, height: 1)
                        .id(IosListOffsetMarker(rowIdentity: row.id))
                        .preference(key: IosListScrollGeometryKey.self,
                                    value: IosListScrollGeometry(offsetMarker: row.id))
                }
            }
        }
        .allowsHitTesting(false)
        .accessibilityHidden(true)
    }

    var body: some View {
        GeometryReader { viewport in
            let context = IosListScrollContext(rows: adapter.rows, size: viewport.size, textSize: textSize)
            ScrollViewReader { reader in
                ScrollView {
                    LazyVStack(spacing: 0) {
                        ForEach(adapter.rows) { row in
                            rowContent(row)
                                .background { measurement(for: row) }
                                .id(row.id)
                        }
                    }
                }
                .coordinateSpace(name: coordinateSpace)
                .scrollBounceBehavior(.basedOnSize)
                .onAppear { restore(reader, context: context) }
                .onChange(of: context) { restore(reader, context: context) }
                .onPreferenceChange(IosListScrollGeometryKey.self) {
                    observe($0, context: context, reader: reader)
                }
            }
        }
        .onDisappear {
            restoreRequest += 1
            restoring = true
            restoreContext = nil
            settleRestore?.cancel()
            adapter.flushScrollObservation()
        }
    }
}

private struct IosWindowView: View {
    @ObservedObject var scene: IosWindowSceneModel
    let viewport: CGSize
    @Environment(\.colorSchemeContrast) private var contrast
    @Environment(\.materialAppearance) private var material

    private func controls(_ snapshot: IosWindowSnapshot) -> some View {
        AppleConstraintLayout(definition: snapshot.state.layout, viewport: viewport) {
            ForEach(snapshot.buttons) { IosButtonControl(adapter: $0) }
            ForEach(snapshot.lists) { IosListControl(adapter: $0) }
            ForEach(snapshot.custom.filter { $0.overlayControlID == 0 }) { item in
                item.view.overlay(alignment: .bottom) {
                    ForEach(snapshot.custom.filter { $0.overlayControlID == item.controlID }) {
                        $0.view
                    }
                }
                .layoutValue(key: AppleControlID.self, value: item.controlID)
            }
        }
    }

    var body: some View {
        if let snapshot = scene.snapshot, viewport.width >= 1, viewport.height >= 1 {
            ViewThatFits {
                controls(snapshot)
                ScrollView([.horizontal, .vertical]) {
                    controls(snapshot)
                }
                .scrollBounceBehavior(.basedOnSize)
            }
            .background(snapshot.state.softenDark && contrast != .increased ?
                        Color(white: material ? 0.125 : 0.18) : Color.clear)
        }
    }
}

private struct IosPagePicker: View {
    @ObservedObject var host: IosApplicationHost

    var body: some View {
        GeometryReader { geometry in
            ScrollViewReader { scroll in
                ScrollView(.horizontal) {
                    HStack(spacing: 0) {
                        ForEach(Array(host.pageTokens.enumerated()), id: \.element) { index, token in
                            let selected = token == host.activeToken
                            Button {
                                host.selectPage(token)
                            } label: {
                                Circle()
                                    .fill(selected ? Color.accentColor : Color.secondary.opacity(0.4))
                                    .frame(width: 8, height: 8)
                                    .frame(width: 44, height: 44)
                                    .contentShape(Rectangle())
                            }
                            .buttonStyle(.plain)
                            .accessibilityLabel(Text(host.scenes[token]!.title))
                            .accessibilityAddTraits(selected ? .isSelected : [])
                            .accessibilityIdentifier("mobile-page-\(index)")
                            .id(token)
                        }
                    }
                    .frame(minWidth: geometry.size.width)
                }
                .scrollIndicators(.hidden)
                .scrollBounceBehavior(.basedOnSize)
                .onChange(of: host.activeToken, initial: true) {
                    if let token = host.activeToken { scroll.scrollTo(token, anchor: .center) }
                }
            }
        }
        .frame(height: 44)
        .accessibilityIdentifier("mobile-pages")
    }
}

struct IosSystemSettings: Equatable {
    let displayScale: Double
    let bodyTextScale: Double
    let dark: Bool
    let highContrast: Bool
    let reducedMotion: Bool
    let voiceOver: Bool

    func bridgeSettings() -> ATIosDeviceSettings {
        ATIosDeviceSettings(displayScale: displayScale, bodyTextScale: bodyTextScale,
            dark: dark, highContrast: highContrast, reducedMotion: reducedMotion, voiceOver: voiceOver)
    }
}

private func colorSchemePreference(for state: ATIosWindowState?,
                                   contrast: ColorSchemeContrast) -> ColorScheme? {
    guard contrast != .increased else { return nil }
    switch state?.theme {
    case 1: return .light
    case 2: return .dark
    default: return nil
    }
}

private struct IosSettingsView: View {
    @ObservedObject var host: IosApplicationHost
    @Environment(\.colorSchemeContrast) private var contrast
    @Environment(\.colorScheme) private var scheme
    @Environment(\.materialAppearance) private var material

    var body: some View {
        if let settings = host.settingsState { content(settings) }
    }

    private func content(_ settings: ATIosSettingsState) -> some View {
        let state = host.mainScene?.snapshot?.state
        let softDark = state?.softenDark == true && contrast != .increased
        let preferredScheme = colorSchemePreference(for: state, contrast: contrast)
        return NavigationStack {
            Form {
                ForEach(Array(settings.groups.enumerated()), id: \.offset) { groupIndex, group in
                    Section(group.title.replacingOccurrences(of: "&", with: "")) {
                        ForEach(Array(group.items.enumerated()), id: \.offset) { itemIndex, item in
                            Button {
                                host.executeMenu(group: groupIndex, item: itemIndex)
                            } label: {
                                HStack {
                                    Text(item.title)
                                    Spacer()
                                    if material {
                                        Image(systemName: item.isSelected ? "largecircle.fill.circle" : "circle")
                                            .foregroundStyle(item.isSelected ? Color.accentColor : .secondary)
                                            .accessibilityHidden(true)
                                    } else if item.isSelected {
                                        Image(systemName: "checkmark")
                                            .accessibilityHidden(true)
                                    }
                                }
                            }
                            .foregroundStyle(Color.primary)
                            .accessibilityAddTraits(item.isSelected ? .isSelected : [])
                        }
                    }
                }
            }
            .scrollContentBackground(softDark || material ? .hidden : .automatic)
            .background(softDark ? Color(white: material ? 0.125 : 0.18) :
                material ? IosMaterialPalette(dark: (preferredScheme ?? scheme) == .dark).surface : .clear)
            .navigationTitle(settings.title)
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .confirmationAction) {
                    Button(settings.doneTitle) { host.setSettingsPresented(false) }
                        .accessibilityIdentifier("settings-done")
                }
            }
        }
        .preferredColorScheme(preferredScheme)
    }
}

public struct IosApplicationRootView: View {
    @ObservedObject public var host: IosApplicationHost
    @Environment(\.scenePhase) private var phase
    @Environment(\.displayScale) private var displayScale
    @Environment(\.colorScheme) private var scheme
    @Environment(\.colorSchemeContrast) private var contrast
    @Environment(\.accessibilityReduceMotion) private var reducedMotion
    @Environment(\.accessibilityVoiceOverEnabled) private var voiceOver
    @ScaledMetric(relativeTo: .body) private var bodyTextScale = 1.0
    private let usesMaterialAppearance: Bool

    public init(host: IosApplicationHost, usesMaterialAppearance: Bool = false) {
        self.host = host
        self.usesMaterialAppearance = usesMaterialAppearance
    }

    private var palette: IosMaterialPalette {
        IosMaterialPalette(dark: (preferredScheme ?? scheme) == .dark)
    }

    private var canShowSettings: Bool {
        host.activeToken != nil && host.activeToken == host.mainScene?.id
    }

    private func settingsButton(_ settings: ATIosSettingsState) -> some View {
        Button {
            host.setSettingsPresented(true)
        } label: {
            Label(settings.title, systemImage: "gearshape")
                .labelStyle(.iconOnly)
                .frame(minWidth: 44, minHeight: 44)
        }
        .accessibilityIdentifier("catalog-settings")
    }

    private var materialBar: some View {
        HStack(spacing: 12) {
            let heading = Text(host.activeScene?.title ?? "")
                .font(.title3.weight(.medium))
                .accessibilityAddTraits(.isHeader)
                .accessibilityIdentifier("catalog-page-title")
            if host.pageTokens.count > 1 {
                heading.accessibilityAdjustableAction { direction in
                    switch direction {
                    case .increment: host.swipe(1)
                    case .decrement: host.swipe(-1)
                    @unknown default: break
                    }
                }
            } else { heading }
            Spacer(minLength: 0)
            if canShowSettings, let settings = host.settingsState {
                settingsButton(settings).foregroundStyle(.primary)
            }
        }
        .padding(.horizontal, 16)
        .frame(minHeight: 56)
        .background {
            (contrast == .increased ? palette.surface : palette.bar)
                .shadow(color: .black.opacity(0.16), radius: 2, y: 1)
        }
        .zIndex(1)
    }

    private var preferredScheme: ColorScheme? {
        colorSchemePreference(for: host.activeScene?.snapshot?.state, contrast: contrast)
    }

    private var settingsPresentation: Binding<Bool> {
        Binding(get: { host.settingsState?.isPresented == true },
                set: { host.setSettingsPresented($0) })
    }

    private var settings: IosSystemSettings {
        IosSystemSettings(displayScale: displayScale, bodyTextScale: bodyTextScale,
            dark: scheme == .dark, highContrast: contrast == .increased,
            reducedMotion: reducedMotion, voiceOver: voiceOver)
    }

    private func navigateSwipe(_ translation: CGSize) {
        let horizontal = abs(translation.width)
        let vertical = abs(translation.height)
        if horizontal > 60 && horizontal > vertical * 2 {
            host.swipe(translation.width < 0 ? 1 : -1)
        } else if translation.height < -60 && vertical > horizontal * 2,
                  let main = host.mainScene, host.activeToken != main.id {
            host.selectPage(main.id)
        }
    }

    public var body: some View {
        NavigationStack {
            VStack(spacing: 0) {
                if usesMaterialAppearance { materialBar }
                GeometryReader { geometry in
                    Group {
                        if let scene = host.activeScene {
                            IosWindowView(scene: scene, viewport: geometry.size).id(scene.id)
                        } else {
                            ProgressView()
                        }
                    }
                    .frame(maxWidth: .infinity, maxHeight: .infinity)
                    .onChange(of: geometry.size, initial: true) { host.reportViewport(geometry.size) }
                }
                .clipped()
                if !usesMaterialAppearance && host.pageTokens.count > 1 { IosPagePicker(host: host) }
            }
            .contentShape(Rectangle())
            .simultaneousGesture(DragGesture(minimumDistance: 40, coordinateSpace: .global)
                .onEnded { navigateSwipe($0.translation) })
            .navigationTitle(host.activeScene?.title ?? "")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar(usesMaterialAppearance ? .hidden : .automatic, for: .navigationBar)
            .toolbar {
                if !usesMaterialAppearance, canShowSettings, let settings = host.settingsState {
                    ToolbarItem(placement: .topBarTrailing) {
                        settingsButton(settings)
                    }
                }
            }
            .background(usesMaterialAppearance ? palette.surface : .clear)
            // Keep the override below the observer of the live iOS appearance.
            .environment(\.colorScheme, preferredScheme ?? scheme)
        }
        .background {
            if usesMaterialAppearance {
                IosMaterialPalette(dark: scheme == .dark).bar.ignoresSafeArea(edges: .top)
            }
        }
        .sheet(isPresented: settingsPresentation) {
            IosSettingsView(host: host)
        }
        .environment(\.materialAppearance, usesMaterialAppearance)
        .tint(usesMaterialAppearance && contrast != .increased ? palette.accent : nil)
        .onChange(of: settings, initial: true) {
            host.observeSettings(settings)
        }
        .onChange(of: phase, initial: true) {
            if phase == .active {
                host.observeSettings(settings)
                host.sceneDidBecomeActive()
            } else {
                host.sceneWillDeactivate()
            }
        }
    }
}

private struct IosPresentation {
    var pages: [UInt64] = []
    var active: UInt64?
    var settings: ATIosSettingsState?
}

public final class IosApplicationHost: NSObject, ObservableObject, ATIosApplicationBridgeDelegate {
    public var buttonContent: IosButtonContent?
    public var willStopSession: (() -> Void)?
    public var sessionDidFinish: ((Int32) -> Void)?

    private let bridgeFactory: (ATIosApplicationBridgeDelegate) -> ATIosApplicationBridge
    private(set) var bridge: ATIosApplicationBridge!
    private(set) var scenes: [UInt64: IosWindowSceneModel] = [:]
    private(set) var buttons: [UInt64: IosButtonAdapter] = [:]
    private(set) var lists: [UInt64: IosListAdapter] = [:]
    @Published private var presentation = IosPresentation()
    private var pendingPresentation = IosPresentation()
    private var started = false
    private var stopping = false
    private(set) var applicationActive = false
    private var manualStop = false
    private(set) var latestViewport = CGSize.zero
    private(set) var latestSettings: ATIosDeviceSettings?
    private var lastExitStatus: Int?
    private var lastBackgroundSaveStatus: Int?
    private var pendingBackgroundSaves = 0
    private var backgroundSaveFailure: Int?
    private let suspension = IosSuspensionAssertion()

    var pageTokens: [UInt64] { presentation.pages }
    var activeToken: UInt64? { presentation.active }
    var settingsState: ATIosSettingsState? { presentation.settings }
    var activeScene: IosWindowSceneModel? { activeToken.flatMap { scenes[$0] } }
    var mainScene: IosWindowSceneModel? { pageTokens.first.flatMap { scenes[$0] } }
    public var isRunning: Bool { started && !stopping }

    public init(bridgeFactory: @escaping
        (ATIosApplicationBridgeDelegate) -> ATIosApplicationBridge) {
        self.bridgeFactory = bridgeFactory
    }

    deinit { bridge?.requestStop() }

    // Extend the next published snapshot of an existing model window.
    // The application presenter remains responsible for data and commands.
    public func setCustomContent(token: UInt64, parent: UInt64, order: UInt32,
                                 view: AnyView, overlayControl: UInt32 = 0) {
        scenes[parent]!.pendingCustom[token] = IosCustomContent(
            id: token, controlID: order, overlayControlID: overlayControl, view: view)
    }

    public func removeCustomContent(token: UInt64, parent: UInt64) {
        scenes[parent]!.pendingCustom.removeValue(forKey: token)
    }

    func observeSettings(_ settings: IosSystemSettings) {
        let value = settings.bridgeSettings()
        latestSettings = value
        if started && !stopping { bridge.observeDeviceSettings(value) }
    }

    public func startIfNeeded() {
        guard !started && !manualStop && applicationActive else { return }
        startSession()
    }

    private func startSession() {
        started = true
        stopping = false
        bridge = bridgeFactory(self)
        if let latestSettings { bridge.observeDeviceSettings(latestSettings) }
        bridge.start()
        bridge.submitViewportWidth(latestViewport.width, height: latestViewport.height)
    }

    public func lastModelExitCode() -> Int? { lastExitStatus }

    func executeMenu(group: Int, item: Int) {
        guard started && !stopping else { return }
        bridge.executeMenuGroup(UInt(group), item: UInt(item))
    }

    func setSettingsPresented(_ presented: Bool) {
        guard started && !stopping, let settingsState,
              settingsState.isPresented != presented else { return }
        bridge.submitSettingsPresented(presented)
    }

    public func reportViewport(_ size: CGSize) {
        latestViewport = size
        if started && !stopping { bridge.submitViewportWidth(size.width, height: size.height) }
    }

    public func swipe(_ delta: Int) {
        if started && !stopping { bridge.submitMobileSwipe(delta) }
    }

    public func selectPage(_ token: UInt64) {
        if started && !stopping && pageTokens.contains(token) { bridge.submitMobilePage(token) }
    }

    public func closeDetailFromUi() {
        guard started && !stopping, let scene = activeScene, activeToken != pageTokens.first else { return }
        if bridge.requestCloseWindow(scene.id) { beginStopping() }
    }

    public func requestStop() {
        guard !manualStop else { return }
        manualStop = true
        if !started {
            // An embedding app can replace its session before the view mounts.
            // Complete its normal teardown and persistence before replacement.
            guard sessionDidFinish != nil, lastExitStatus == nil else { return }
            startSession()
        }
        guard !stopping else { return }
        for list in lists.values { list.flushScrollObservation() }
        beginStopping()
        bridge.requestStop()
    }

    private func beginStopping() {
        stopping = true
        willStopSession?()
    }

    public func sceneWillDeactivate() {
        guard applicationActive else { return }
        applicationActive = false
        requestBackgroundCheckpoint()
    }

    public func sceneDidEnterBackground() { sceneWillDeactivate() }

    public func sceneDidBecomeActive() {
        applicationActive = true
        startIfNeeded()
    }

    public func requestBackgroundCheckpoint() {
        guard started && !stopping else { return }
        for list in lists.values { list.flushScrollObservation() }
        lastBackgroundSaveStatus = nil
        if pendingBackgroundSaves == 0 { backgroundSaveFailure = nil }
        pendingBackgroundSaves += 1
        suspension.begin()
        bridge.requestBackgroundSave()
    }

    public func lastBackgroundSaveExitCode() -> Int? { lastBackgroundSaveStatus }

    public func bridge(_ bridge: ATIosApplicationBridge, loadWindow token: UInt64) {
        scenes[token] = IosWindowSceneModel(token: token, state: bridge.windowState(token))
    }

    public func bridge(_ bridge: ATIosApplicationBridge, syncWindow token: UInt64) {
        scenes[token]!.state = bridge.windowState(token)
    }

    public func bridge(_ bridge: ATIosApplicationBridge, unloadWindow token: UInt64) {
        scenes.removeValue(forKey: token)
    }

    public func bridge(_ bridge: ATIosApplicationBridge,
                       applyMobilePages tokens: [NSNumber], activeToken token: UInt64) {
        pendingPresentation.pages = tokens.map(\.uint64Value)
        pendingPresentation.active = token
    }

    public func bridge(_ bridge: ATIosApplicationBridge, syncSettings settings: ATIosSettingsState) {
        pendingPresentation.settings = settings
    }

    public func bridge(_ bridge: ATIosApplicationBridge, loadButton token: UInt64) {
        let state = bridge.buttonState(token)
        let adapter = IosButtonAdapter(token: token, commandSink: bridge, contentBuilder: buttonContent)
        adapter.sync(state)
        buttons[token] = adapter
        scenes[state.parentToken]!.buttons.append(adapter)
    }

    public func bridge(_ bridge: ATIosApplicationBridge, syncButton token: UInt64) {
        buttons[token]!.sync(bridge.buttonState(token))
    }

    public func bridge(_ bridge: ATIosApplicationBridge, unloadButton token: UInt64) {
        let adapter = buttons.removeValue(forKey: token)!
        adapter.disconnect()
        for scene in scenes.values { scene.buttons.removeAll { $0 === adapter } }
    }

    public func bridge(_ bridge: ATIosApplicationBridge, loadList token: UInt64) {
        let state = bridge.listState(token)
        let adapter = IosListAdapter(token: token, commandSink: bridge)
        adapter.sync(state)
        lists[token] = adapter
        scenes[state.parentToken]!.lists.append(adapter)
    }

    public func bridge(_ bridge: ATIosApplicationBridge, syncList token: UInt64) {
        lists[token]!.sync(bridge.listState(token))
    }

    public func bridge(_ bridge: ATIosApplicationBridge, unloadList token: UInt64) {
        let adapter = lists.removeValue(forKey: token)!
        adapter.disconnect()
        for scene in scenes.values { scene.lists.removeAll { $0 === adapter } }
    }

    public func bridgeDidFinishPublication(_ bridge: ATIosApplicationBridge) {
        // Project each complete presenter graph after its structure and
        // controls have been reconciled on the main thread.
        for scene in scenes.values { scene.publish() }
        presentation = pendingPresentation
    }

    public func bridgeModelDidFinish(_ bridge: ATIosApplicationBridge) {
        if !stopping { beginStopping() }
        let status = bridge.finishTeardown()
        lastExitStatus = status
        self.bridge = nil
        started = false
        stopping = false
        pendingPresentation = IosPresentation()
        presentation = pendingPresentation
        suspension.end()
        sessionDidFinish?(Int32(status))
    }

    public func bridge(_ bridge: ATIosApplicationBridge, backgroundSaveDidFinish result: Int) {
        if result != 0 { backgroundSaveFailure = result }
        pendingBackgroundSaves -= 1
        if pendingBackgroundSaves == 0 {
            lastBackgroundSaveStatus = backgroundSaveFailure ?? result
            suspension.end()
        }
    }
}
