import SwiftUI
#if os(macOS)
import AppTraverseMacUI
import AppTraverseMacBridge
#else
import AppTraverseIosUI
import AppTraverseIosBridge
#endif
#if os(macOS)
import AppKit
#else
import UIKit
#endif

enum ChatRole { case host, client }
struct ChatControlView {
    let id: UInt32, revision: UInt64
    let text: String, accessibleLabel: String, rows: [String]
    let enabled: Bool, visible: Bool, readOnly: Bool
    init(_ v: [String: Any]) {
        id = (v["id"] as! NSNumber).uint32Value
        revision = (v["revision"] as! NSNumber).uint64Value
        accessibleLabel = v["accessibleLabel"] as! String
        text = v["text"] as! String; rows = v["rows"] as! [String]
        enabled = v["enabled"] as! Bool; visible = v["visible"] as! Bool; readOnly = v["readOnly"] as! Bool
    }
}
final class ChatPresenter: ObservableObject {
    private(set) var role: ChatRole
    @Published var controls: [ChatControlView] = []
    @Published var layout: ATAppleWindowLayout?
    @Published var compactLayout: ATAppleWindowLayout?
    @Published var theme = 0
    @Published var softenDark = false
    @Published var focusSequence: UInt64 = 0
    private(set) var focusControl: UInt32 = 0
    @Published var input = "" { didSet {
        if !applying { pendingInput = bridge.editControl(107, text: input) }
    } }
    @Published var invite = "" { didSet {
        if !applying { pendingInvite = bridge.editControl(103, text: invite) }
    } }
    @Published var title = ""
    @Published var uid = ""
    @Published var status = ""
    @Published var participants: [String] = []
    @Published var messages: [String] = []
    @Published var transcriptRows: [AppleTranscriptRow] = []
    @Published var transcriptAnchor = AppleTextScrollAnchor(id: "", utf8Offset: 0)
    @Published var ready = false
    @Published var inRoom = false
    @Published var labels: [String] = []
    var x: CGFloat = 0, y: CGFloat = 0, restoreWidth: CGFloat = 0, restoreHeight: CGFloat = 0
    var hasExplicitPlacement = false
    var chromeChanged: (() -> Void)?
    private var applying = false
    private var pendingInput: UInt64 = 0
    private var pendingInvite: UInt64 = 0
    let transcriptScroll = AppleTranscriptScrollHandle()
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
    func checkpoint(_ completion: @escaping (Bool) -> Void) {
        transcriptScroll.flushObservation(); bridge.checkpoint(completion)
    }
    func stop() {
        guard !stopped else { return }
        transcriptScroll.flushObservation(); stopped = true; bridge.stop()
    }
    func click(_ id: UInt32) {
        let target = bridge.clickControl(id)
        if target != 0 { focusControl = target; focusSequence &+= 1 }
    }
    func accept(_ id: UInt32) { bridge.acceptControl(id) }
    func observeTranscript(_ anchor: AppleTextScrollAnchor) {
        guard !stopped else { return }
        bridge.observeTranscript(anchor.id, offset: anchor.utf8Offset)
    }
    func join() { click(104) }
    #if os(macOS)
    func observeEnvironment() { bridge.observeEnvironment() }
    func observeWindow(_ window: NSWindow, commit: Bool) { bridge.observeWindow(window, commit: commit) }
    func applyWindowPlacement(_ window: NSWindow) -> Bool { bridge.applyWindowPlacement(window) }
    func applyWindowMode(_ window: NSWindow) -> Bool { bridge.applyWindowMode(window) }
    func observeWindowMode(_ window: NSWindow) { bridge.observeWindowMode(window) }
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
    func send() { click(108) }
    func copyID() {
        guard !controls.isEmpty, controls[2].enabled, !stopped else { return }
        click(102)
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
        transcriptScroll.flushObservation()
        let value = bridge.snapshot() as! [String: Any]
        guard value["loaded"] as! Bool else { return }
        applying = true
        layout = (value["layout"] as! ATAppleWindowLayout)
        compactLayout = (value["compactLayout"] as! ATAppleWindowLayout)
        theme = (value["theme"] as! NSNumber).intValue
        softenDark = value["softenDark"] as! Bool
        controls = (value["controls"] as! [[String: Any]]).map(ChatControlView.init)
        // Keep the native text field and caret until the model has consumed
        // its latest edit. Avoid assigning unchanged text to the binding.
        if controls[9].revision >= pendingInput && input != controls[9].text { input = controls[9].text }
        if controls[3].revision >= pendingInvite && invite != controls[3].text { invite = controls[3].text }
        labels = value["labels"] as! [String]; title = value["title"] as! String
        uid = value["uid"] as! String; status = value["status"] as! String
        participants = value["participants"] as! [String]; messages = value["messages"] as! [String]
        let messageIDs = value["messageIDs"] as! [String]
        transcriptRows = messages.indices.map { AppleTranscriptRow(id: messageIDs[$0], text: messages[$0]) }
        transcriptAnchor = AppleTextScrollAnchor(id: value["transcriptID"] as! String,
            utf8Offset: (value["transcriptResolvedOffset"] as! NSNumber).uint32Value)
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

// The same published slots and constraints drive desktop and compact views.
// SwiftUI contributes native measurements; the library solver owns rectangles.
struct ChatPanel: View {
    @ObservedObject var presenter: ChatPresenter
    @FocusState private var focusedControl: UInt32?
    @Environment(\.colorSchemeContrast) private var contrast
    @Environment(\.colorScheme) private var systemScheme

    private func state(_ slot: ChatSlot) -> ChatControlView { presenter.controls[slot.rawValue] }
    private var preferredScheme: ColorScheme? {
        guard contrast != .increased else { return nil }
        switch presenter.theme {
        case 1: return .light
        case 2: return .dark
        default: return nil
        }
    }

    @ViewBuilder
    private func edit(_ slot: ChatSlot, value: Binding<String>, identifier: String) -> some View {
        let control = state(slot)
        if control.readOnly {
            // SwiftUI's disabled TextField also disables selection. A read-only
            // projection stays selectable and retains the control slot identity.
            Text(control.text).lineLimit(1).truncationMode(.middle)
                .textSelection(.enabled)
                .frame(maxWidth: .infinity, alignment: .leading)
                .accessibilityLabel(control.accessibleLabel)
                .accessibilityValue(control.text)
                .disabled(!control.enabled)
                .accessibilityIdentifier(identifier)
        } else {
            TextField(control.accessibleLabel, text: value)
                .textFieldStyle(.roundedBorder)
                .focused($focusedControl, equals: control.id)
                .onSubmit { presenter.accept(control.id) }
                .disabled(!control.enabled)
                .accessibilityIdentifier(identifier)
        }
    }

    private func button(_ slot: ChatSlot, identifier: String) -> some View {
        let control = state(slot)
        return Button { presenter.click(control.id) } label: {
            Text(control.text)
                #if os(iOS)
                .lineLimit(1)
                .frame(minWidth: 44, minHeight: 44)
                #endif
        }
        #if os(iOS)
        // Keep the native label width when the layout solver measures at zero width.
        .fixedSize(horizontal: true, vertical: false)
        #endif
        .disabled(!control.enabled)
        .accessibilityIdentifier(identifier)
    }

    private func participantList(_ slot: ChatSlot, label: ChatSlot, identifier: String) -> some View {
        let control = state(slot)
        return ScrollView {
            LazyVStack(alignment: .leading, spacing: 6) {
                ForEach(Array(control.rows.enumerated()), id: \.offset) { _, text in
                    Text(text).textSelection(.enabled)
                        .frame(maxWidth: .infinity, alignment: .leading)
                }
            }.frame(maxWidth: .infinity, alignment: .leading)
        }
        .accessibilityLabel(state(label).text)
        .accessibilityIdentifier(identifier)
        .disabled(!control.enabled)
    }

    @ViewBuilder
    private func control(_ slot: ChatSlot) -> some View {
        switch slot {
        case .idLabel, .peopleLabel, .messagesLabel, .status:
            Text(state(slot).text)
                .font(slot == .status ? .caption : .body)
                .accessibilityIdentifier(slot == .status ? "chat.status" : "chat.label.\(state(slot).id)")
        case .ownID:
            edit(slot, value: .constant(state(slot).text), identifier: "chat.uid")
        case .invite:
            edit(slot, value: $presenter.invite, identifier: "chat.invite")
        case .input:
            edit(slot, value: $presenter.input, identifier: "chat.input")
        case .copy: button(slot, identifier: "chat.copy")
        case .join: button(slot, identifier: "chat.join")
        case .send: button(slot, identifier: "chat.send")
        case .people:
            participantList(slot, label: .peopleLabel, identifier: "chat.participants")
        case .messages:
            AppleReadOnlyTranscript(rows: presenter.transcriptRows, anchor: presenter.transcriptAnchor,
                label: state(.messagesLabel).text, identifier: "chat.messages", handle: presenter.transcriptScroll) { [weak presenter = presenter] anchor in
                    presenter?.observeTranscript(anchor)
                }
                .disabled(!state(slot).enabled)
        }
    }

    @ViewBuilder
    private var panelContent: some View {
        if presenter.controls.isEmpty {
            ProgressView().frame(maxWidth: .infinity, maxHeight: .infinity)
        } else {
            GeometryReader { geometry in
                ScrollView([.horizontal, .vertical]) {
                    AppleConstraintLayout(definition: presenter.layout!, viewport: geometry.size,
                        compactDefinition: compactDefinition) {
                        ForEach(presenter.controls.indices, id: \.self) { index in
                            if presenter.controls[index].visible {
                                control(ChatSlot(rawValue: index)!)
                                    .layoutValue(key: AppleControlID.self, value: presenter.controls[index].id)
                            }
                        }
                    }
                }
            }
        }
    }

    var body: some View {
        panelContent
        .onChange(of: presenter.focusSequence) { _ in focusedControl = presenter.focusControl }
        .background(panelBackground)
        #if os(iOS)
        // Scope the app preference below PhoneChatView's OS-settings observer.
        .environment(\.colorScheme, preferredScheme ?? systemScheme)
        #else
        .preferredColorScheme(preferredScheme)
        #endif
    }

    private var panelBackground: Color {
        if presenter.softenDark && contrast != .increased &&
            (preferredScheme ?? systemScheme) == .dark { return Color(white: 0.18) }
        #if os(iOS)
        return Color(uiColor: .systemBackground)
        #else
        return .clear
        #endif
    }

    private var compactDefinition: ATAppleWindowLayout? {
        #if os(iOS)
        return presenter.compactLayout
        #else
        return nil
        #endif
    }
}
