import SwiftUI
#if os(macOS)
import AppKit
#else
import UIKit
#endif

enum ChatRole { case host, client }
private enum ChatAppearance: Int {
    case system, light, dark

    var colorScheme: ColorScheme? {
        switch self {
        case .system: return nil
        case .light: return .light
        case .dark: return .dark
        }
    }
}

struct ChatControlView {
    let text: String, rows: [String]
    let enabled: Bool, visible: Bool, readOnly: Bool
    init(_ v: [String: Any]) {
        text = v["text"] as! String; rows = v["rows"] as! [String]
        enabled = v["enabled"] as! Bool; visible = v["visible"] as! Bool; readOnly = v["readOnly"] as! Bool
    }
}
fileprivate struct ChatTranscriptRow: Identifiable, Equatable {
    let id: String
    let text: String
}

fileprivate struct ChatTranscriptPublication: Equatable {
    var rows: [ChatTranscriptRow] = []
    var revision: UInt64 = 0
    var anchorID = ""
    var resolvedID = ""
}

final class ChatPresenter: ObservableObject {
    private(set) var role: ChatRole
    @Published var controls: [ChatControlView] = []
    @Published var input = "" { didSet {
        if !applying { submittedEdit = max(submittedEdit, acknowledgedEdit) + 1
            pendingInput = submittedEdit; bridge.editDraft(input) }
    } }
    @Published var invite = "" { didSet {
        if !applying { submittedEdit = max(submittedEdit, acknowledgedEdit) + 1
            pendingInvite = submittedEdit; bridge.editInvite(invite) }
    } }
    @Published var title = ""
    @Published var uid = ""
    @Published var status = ""
    @Published var participants: [String] = []
    @Published fileprivate var transcript = ChatTranscriptPublication()
    var messages: [String] { transcript.rows.map(\.text) }
    @Published var ready = false
    @Published var inRoom = false
    @Published var labels: [String] = []
    @Published private(set) var preferredColorScheme: ColorScheme?
    var x: CGFloat = 0, y: CGFloat = 0, restoreWidth: CGFloat = 0, restoreHeight: CGFloat = 0
    var hasExplicitPlacement = false
    var chromeChanged: (() -> Void)?
    private var applying = false
    private var submittedEdit: UInt64 = 0
    private var acknowledgedEdit: UInt64 = 0
    private var pendingInput: UInt64 = 0
    private var pendingInvite: UInt64 = 0
    private var consumedCopy: UInt64 = 0
    private var bridge: ATChatBridge!
    private(set) var stopped = false
    #if CHAT_ACCEPTANCE
    var published: (([String: Any]) -> Void)?
    #endif
    init(profile: String, name: String, role: ChatRole, initialHost: String) {
        self.role = role
        bridge = ATChatBridge(profile: profile, name: name, host: role == .host, initialHost: initialHost,
                              loadOnly: CommandLine.arguments.contains("--load-only")) { [weak self] in self?.refresh() }
    }
    func registerApplePushToken(_ token: String) { bridge.registerApplePushToken(token) }
    func start() -> Bool { bridge.start() }
    func checkpoint(_ completion: @escaping (Bool) -> Void) { bridge.checkpoint(completion) }
    func stop() { guard !stopped else { return }; stopped = true; bridge.stop() }
    func join() { bridge.join() }
    #if os(macOS)
    func observeEnvironment() { bridge.observeEnvironment() }
    func observeWindow(_ window: NSWindow, commit: Bool) { bridge.observeWindow(window, commit: commit) }
    func applyWindowPlacement(_ window: NSWindow) -> Bool { bridge.applyWindowPlacement(window) }
    func resetWindowPlacement() { bridge.resetWindowPlacement() }
    #else
    func observeMobileSettings(_ settings: ATIosDeviceSettings) { bridge.observeMobileSettings(settings) }
    func reportMobileViewport(_ size: CGSize) {
        guard size.width.isFinite, size.height.isFinite,
              size.width >= 1, size.height >= 1,
              size.width <= CGFloat(Int32.max), size.height <= CGFloat(Int32.max) else { return }
        bridge.reportMobileViewport(width: Int32(size.width.rounded()), height: Int32(size.height.rounded()))
    }
    #endif
    func send() { bridge.send() }
    fileprivate func observeTranscriptScroll(_ messageID: String) {
        if !stopped { bridge.observeTranscriptScroll(messageID: messageID) }
    }
    func copyID() {
        guard !controls.isEmpty, controls[2].enabled, !stopped else { return }
        bridge.copyID()
    }
    private func applyCopyRequest(_ request: UInt64) {
        guard request != consumedCopy else { return }
        consumedCopy = request
        #if os(macOS)
        NSPasteboard.general.clearContents()
        bridge.clipboardResult(NSPasteboard.general.setString(controls[1].text, forType: .string))
        #else
        UIPasteboard.general.string = controls[1].text; bridge.clipboardResult(true)
        #endif
    }
    func refresh() {
        guard !stopped else { return }
        let value = bridge.snapshot() as! [String: Any]
        guard value["loaded"] as! Bool else { return }
        applying = true
        controls = (value["controls"] as! [[String: Any]]).map(ChatControlView.init)
        acknowledgedEdit = (value["editRevision"] as! NSNumber).uint64Value
        submittedEdit = max(submittedEdit, acknowledgedEdit)
        // Keep the native text field and caret until the model has consumed
        // its latest edit. Avoid assigning unchanged text to the binding.
        if acknowledgedEdit >= pendingInput && input != controls[9].text { input = controls[9].text }
        if acknowledgedEdit >= pendingInvite && invite != controls[3].text { invite = controls[3].text }
        labels = value["labels"] as! [String]; title = value["title"] as! String
        uid = value["uid"] as! String; status = value["status"] as! String
        participants = value["participants"] as! [String]
        let messageIDs = value["messageIDs"] as! [String]
        let messages = value["messages"] as! [String]
        precondition(messageIDs.count == messages.count, "SharedNode transcript IDs and rows differ")
        let rows = zip(messageIDs, messages).map { ChatTranscriptRow(id: $0.0, text: $0.1) }
        var nextTranscript = transcript
        if rows != nextTranscript.rows {
            nextTranscript.rows = rows
            nextTranscript.revision &+= 1
        }
        nextTranscript.anchorID = value["transcriptAnchorID"] as! String
        nextTranscript.resolvedID = value["resolvedTranscriptID"] as! String
        if nextTranscript != transcript { transcript = nextTranscript }
        guard let appearance = ChatAppearance(rawValue: (value["appearance"] as! NSNumber).intValue) else {
            preconditionFailure("Invalid SharedNode Chat appearance mode")
        }
        if preferredColorScheme != appearance.colorScheme { preferredColorScheme = appearance.colorScheme }
        ready = value["ready"] as! Bool; inRoom = value["in_room"] as! Bool
        role = (value["host"] as! Bool) ? .host : .client
        x = CGFloat((value["x"] as! NSNumber).doubleValue); y = CGFloat((value["y"] as! NSNumber).doubleValue)
        restoreWidth = CGFloat((value["restoreWidth"] as! NSNumber).doubleValue)
        restoreHeight = CGFloat((value["restoreHeight"] as! NSNumber).doubleValue)
        hasExplicitPlacement = value["hasExplicitPlacement"] as! Bool
        applying = false; chromeChanged?()
        applyCopyRequest((value["copyRequest"] as! NSNumber).uint64Value)
        #if CHAT_ACCEPTANCE
        published?(value)
        #endif
    }
}
private enum ChatSlot: Int {
    case idLabel, ownID, copy, invite, join, peopleLabel, people
    case messagesLabel, messages, input, send, status
}

private struct ChatTranscriptLayout: Equatable {
    struct Surface: Equatable {
        let revision: UInt64
        let anchorID: String
        let resolvedID: String
        let viewport: CGSize
        let content: CGRect
    }

    var surface: Surface? = nil
    var rows: [String: CGRect] = [:]
}

private struct ChatTranscriptLayoutKey: PreferenceKey {
    static let defaultValue = ChatTranscriptLayout()

    static func reduce(value: inout ChatTranscriptLayout, nextValue: () -> ChatTranscriptLayout) {
        let next = nextValue()
        if let surface = next.surface { value.surface = surface }
        value.rows.merge(next.rows) { _, newer in newer }
    }
}

private final class ChatTranscriptViewport {
    struct Destination: Equatable {
        let id: String
        let follow: Bool
        let revision: UInt64
        let viewport: CGSize
    }

    enum Action {
        case scroll(Destination)
        case observe(String)
    }

    private var anchorID: String?
    private var previousLayout: ChatTranscriptLayout?
    private var pendingScroll: Destination?
    private var issuedScroll = false

    func unmount() {
        previousLayout = nil
        pendingScroll = nil
        issuedScroll = false
    }

    func didRequestScroll(_ destination: Destination) -> Bool {
        guard pendingScroll == destination, !issuedScroll else { return false }
        issuedScroll = true
        return true
    }

    func update(_ layout: ChatTranscriptLayout, publication: ChatTranscriptPublication) -> Action? {
        guard let surface = layout.surface, surface.revision == publication.revision,
              surface.anchorID == publication.anchorID, surface.resolvedID == publication.resolvedID,
              surface.viewport.height > 0 else { return nil }
        let previous = previousLayout
        previousLayout = layout
        // The current view owns physical scrolling. Publications after observations
        // acknowledge the gesture and must not move the viewport back.
        let anchor = anchorID ?? publication.anchorID
        let lastID = publication.rows.last?.id
        let follow = anchor.isEmpty
        let targetID = follow ? lastID : (anchor == publication.anchorID
            ? (publication.resolvedID.isEmpty ? nil : publication.resolvedID)
            : publication.rows.first(where: { $0.id == anchor })?.id)
        guard let targetID, let lastID else {
            pendingScroll = nil
            return nil
        }

        let height = surface.viewport.height
        let atEnd = layout.rows[lastID].map { $0.maxY > 0 && $0.maxY <= height + 1 } ?? false
        let target = layout.rows[targetID]
        let targetVisible = target.map { $0.maxY > 0 && $0.minY < height } ?? false
        let atTargetTop = target.map { abs($0.minY) <= 1 } ?? false
        let aligned = follow ? atEnd : atTargetTop || (atEnd && targetVisible)
        let layoutChanged = previous?.surface?.revision != surface.revision ||
            previous?.surface?.viewport != surface.viewport || (anchorID == nil &&
                (previous?.surface?.anchorID != surface.anchorID ||
                 previous?.surface?.resolvedID != surface.resolvedID))
        if layoutChanged {
            pendingScroll = nil
            issuedScroll = false
            // Appending below a row being read leaves its current position intact.
            let stayedVisible = !follow && target.map { frame in
                frame.maxY > 0 && frame.minY < height &&
                    previous?.rows[targetID].map { abs($0.minY - frame.minY) <= 1 } == true
            } == true
            guard !aligned, !stayedVisible else { return nil }
            let destination = Destination(id: targetID, follow: follow, revision: surface.revision,
                                          viewport: surface.viewport)
            pendingScroll = destination
            return .scroll(destination)
        }

        let moved = previous?.surface.map { abs($0.content.minY - surface.content.minY) > 0.05 } ?? false
        if pendingScroll != nil {
            guard issuedScroll else { return nil }
            pendingScroll = nil
            issuedScroll = false
            // A successful restore does not publish a new observation. A no-op
            // request leaves the next actual movement available to the user.
            if aligned { return nil }
        }
        guard moved else { return nil }
        let firstVisible = layout.rows.lazy.filter { $0.value.maxY > 1 && $0.value.minY < height }
            .min { $0.value.minY < $1.value.minY }?.key
        guard let next = atEnd ? "" : firstVisible, next != anchor else { return nil }
        anchorID = next
        return .observe(next)
    }
}

private struct ChatTranscriptView: View {
    let publication: ChatTranscriptPublication
    let title: String
    let enabled: Bool
    let observe: (String) -> Void
    @Namespace private var scrollSpace
    @State private var position = ChatTranscriptViewport()

    private func messageRow(_ row: ChatTranscriptRow) -> some View {
        Text(row.text).textSelection(.enabled)
            .frame(maxWidth: .infinity, alignment: .leading)
            .background {
                GeometryReader { bounds in
                    let frame = bounds.frame(in: .named(scrollSpace))
                    Color.clear.preference(key: ChatTranscriptLayoutKey.self,
                                           value: ChatTranscriptLayout(rows: [row.id: frame]))
                }
            }
            .id(row.id)
    }

    private func updatePosition(_ geometry: ChatTranscriptLayout, reader: ScrollViewProxy) {
        switch position.update(geometry, publication: publication) {
        case .some(.scroll(let target)):
            DispatchQueue.main.async {
                guard position.didRequestScroll(target) else { return }
                var transaction = Transaction(animation: nil)
                transaction.disablesAnimations = true
                withTransaction(transaction) {
                    reader.scrollTo(target.id, anchor: target.follow ? .bottom : .top)
                }
            }
        case .some(.observe(let id)): observe(id)
        case nil: break
        }
    }

    var body: some View {
        GeometryReader { viewport in
            ScrollViewReader { reader in
                ScrollView {
                    LazyVStack(alignment: .leading, spacing: 6) {
                        ForEach(publication.rows) { messageRow($0) }
                    }
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .background {
                        GeometryReader { bounds in
                            let surface = ChatTranscriptLayout.Surface(revision: publication.revision,
                                anchorID: publication.anchorID, resolvedID: publication.resolvedID,
                                viewport: viewport.size, content: bounds.frame(in: .named(scrollSpace)))
                            Color.clear.preference(key: ChatTranscriptLayoutKey.self,
                                                   value: ChatTranscriptLayout(surface: surface))
                        }
                    }
                }
                .coordinateSpace(name: scrollSpace)
                .accessibilityLabel(title)
                .accessibilityIdentifier("chat.messages")
                .disabled(!enabled)
                .onDisappear { position.unmount() }
                .onPreferenceChange(ChatTranscriptLayoutKey.self) { geometry in
                    updatePosition(geometry, reader: reader)
                }
            }
        }
    }
}

// The model owns each control's content and state. SwiftUI measures the
// current font and arranges the controls within the available viewport.
struct ChatPanel: View {
    @ObservedObject var presenter: ChatPresenter

    private func state(_ slot: ChatSlot) -> ChatControlView {
        presenter.controls[slot.rawValue]
    }

    private var roomAddress: some View {
        VStack(alignment: .leading) {
            if state(.idLabel).visible {
                Text(state(.idLabel).text).font(.subheadline)
            }
            HStack {
                if state(.ownID).visible {
                    Text(state(.ownID).text).textSelection(.enabled)
                        .frame(maxWidth: .infinity, alignment: .leading)
                }
                if state(.invite).visible {
                    TextField(state(.idLabel).text, text: $presenter.invite)
                        .textFieldStyle(.roundedBorder)
                        .onSubmit(presenter.join)
                        .disabled(state(.invite).readOnly || !state(.invite).enabled)
                        .accessibilityIdentifier("chat.invite")
                }
                if state(.copy).visible {
                    Button(state(.copy).text, action: presenter.copyID)
                        .disabled(!state(.copy).enabled)
                        .accessibilityIdentifier("chat.copy")
                }
                if state(.join).visible {
                    Button(state(.join).text, action: presenter.join)
                        .disabled(!state(.join).enabled)
                        .accessibilityIdentifier("chat.join")
                }
            }
        }
    }

    @ViewBuilder
    private func history(_ slot: ChatSlot, label: ChatSlot, id: String) -> some View {
        let rows = state(slot).rows
        let title = state(label).text
        VStack(alignment: .leading) {
            if state(label).visible {
                Text(title).font(.headline).accessibilityAddTraits(.isHeader)
            }
            ScrollViewReader { reader in
                ScrollView {
                    LazyVStack(alignment: .leading, spacing: 6) {
                        ForEach(Array(rows.enumerated()), id: \.offset) { index, text in
                            Text(text).textSelection(.enabled)
                                .frame(maxWidth: .infinity, alignment: .leading)
                                .id(index)
                        }
                    }.frame(maxWidth: .infinity, alignment: .leading)
                }
                .accessibilityLabel(title)
                .accessibilityIdentifier(id)
                .disabled(!state(slot).enabled)
                .onAppear { if let last = rows.indices.last { reader.scrollTo(last, anchor: .bottom) } }
                .onChange(of: rows.count) { count in
                    if count > 0 { reader.scrollTo(count - 1, anchor: .bottom) }
                }
            }
        }
    }

    private var transcriptHistory: some View {
        let title = state(.messagesLabel).text
        return VStack(alignment: .leading) {
            if state(.messagesLabel).visible {
                Text(title).font(.headline).accessibilityAddTraits(.isHeader)
            }
            ChatTranscriptView(publication: presenter.transcript, title: title,
                               enabled: state(.messages).enabled,
                               observe: presenter.observeTranscriptScroll)
        }
    }

    private var composer: some View {
        HStack {
            if state(.input).visible {
                TextField(presenter.labels[8], text: $presenter.input)
                    .textFieldStyle(.roundedBorder)
                    .onSubmit(presenter.send)
                    .disabled(state(.input).readOnly || !state(.input).enabled)
                    .accessibilityIdentifier("chat.input")
            }
            if state(.send).visible {
                Button(state(.send).text, action: presenter.send)
                    .disabled(!state(.send).enabled)
                    .accessibilityIdentifier("chat.send")
            }
        }
    }

    var body: some View {
        content.preferredColorScheme(presenter.preferredColorScheme)
    }

    @ViewBuilder private var content: some View {
        if presenter.controls.isEmpty {
            ProgressView().frame(maxWidth: .infinity, maxHeight: .infinity)
        } else {
            VStack(alignment: .leading, spacing: 12) {
                roomAddress
                #if os(macOS)
                HStack(alignment: .top, spacing: 16) {
                    if state(.people).visible {
                        history(.people, label: .peopleLabel, id: "chat.participants")
                            .frame(minWidth: 100, idealWidth: 160, maxWidth: 220)
                    }
                    if state(.messages).visible {
                        transcriptHistory
                            .frame(maxWidth: .infinity, maxHeight: .infinity)
                    }
                }
                #else
                if state(.people).visible {
                    history(.people, label: .peopleLabel, id: "chat.participants")
                        .frame(height: 84)
                }
                if state(.messages).visible {
                    transcriptHistory
                        .frame(maxWidth: .infinity, maxHeight: .infinity)
                }
                #endif
                composer
                if state(.status).visible {
                    Text(state(.status).text).font(.caption)
                        .accessibilityIdentifier("chat.status")
                }
            }
            .padding()
        }
    }
}
