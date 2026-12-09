import SwiftUI

@available(macOS 15.0, iOS 18.0, *)
final class EditorPresenter: ObservableObject {
    @Published var text = "" { didSet {
        if !applying { sequence += 1; bridge.edit(text, revision: revision, sequence: sequence) }
    } }
    @Published var invite = "" { didSet { if !applying { bridge.editInvite(invite) } } }
    @Published var accountInput = "" { didSet { if !applying { bridge.editAccount(accountInput) } } }
    @Published var credentialRequest: UInt64 = 0
    @Published var signedIn = false, accountBusy = false
    @Published var shareInvite = ""
    private var credentialMode: UInt32 = 0
    @Published var uid = "", status = "Opening editor…"
    @Published var inRoom = false, ready = false, canUndo = false, canRedo = false
    @Published var carets: [[String: Any]] = []
    var revision: UInt64 = 0
    private var sequence: UInt64 = 0
    private var applying = false
    private var bridge: ATEditorBridge!
    init() {
        let args = CommandLine.arguments
        func value(_ key: String) -> String? {
            guard let index = args.firstIndex(of: key), index+1 < args.count, !args[index+1].hasPrefix("--") else { return nil }
            return args[index+1]
        }
        let host = !args.contains("--client")
        let folder = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
            .appendingPathComponent("AppTraverse/SharedNodeEditor/"+(host ? "host" : "client"))
        bridge = ATEditorBridge(profile: value("--profile") ?? folder.path, name: value("--name") ?? "Apple",
                                host: host, invite: value("--client") ?? "") { [weak self] in self?.refresh() }
        bridge.configureAccounts(value("--accounts-service") ?? ProcessInfo.processInfo.environment["APPTRAVERSE_EDITOR_ACCOUNTS_UID"] ?? "")
        bridge.configureMailbox(value("--mailbox-service") ?? ProcessInfo.processInfo.environment["APPTRAVERSE_EDITOR_MAILBOX_UID"] ?? "")
        if let capture=value("--capture-ui"){bridge.setCapturePath(capture)}
    }
    func start() { if !bridge.start() { status = "Could not open editor profile" } }
    func stop() { bridge.stop() }
    func checkpoint() { bridge.checkpoint { [weak self] ok in if !ok { self?.status = "Could not save editor replica" } } }
    func action(_ value: UInt32) { bridge.action(value) }
    func submitCredentials(_ password: String) { bridge.submitCredentials(credentialMode,password: password) }
    func select(_ value: TextSelection?) {
        guard !applying, let value else { return }
        if case let .selection(range) = value.indices {
            bridge.selection(UInt64(text[..<range.lowerBound].unicodeScalars.count),
                end: UInt64(text[..<range.upperBound].unicodeScalars.count), revision: revision)
        }
    }
    func rectangles(_ size: CGSize, _ measurements: [[String: Any]]) -> [[String: Any]] {
        bridge.layoutWidth(size.width, height: size.height, measurements: measurements) as! [[String: Any]]
    }
    private func refresh() {
        let value = bridge.snapshot() as! [String: Any]
        guard value["loaded"] as! Bool else { return }
        applying = true
        let acknowledged = (value["sequence"] as! NSNumber).uint64Value
        if acknowledged >= sequence {
            if text != value["text"] as! String { text = value["text"] as! String }
            revision = (value["revision"] as! NSNumber).uint64Value
            sequence = acknowledged
            carets = value["carets"] as! [[String: Any]]
        } else { carets = [] }
        invite = value["invite"] as! String; uid = value["uid"] as! String; status = value["status"] as! String
        inRoom = value["inRoom"] as! Bool; ready = value["ready"] as! Bool
        canUndo = value["canUndo"] as! Bool; canRedo = value["canRedo"] as! Bool
        accountInput = value["accountInput"] as! String; signedIn = value["signedIn"] as! Bool
        accountBusy = value["accountBusy"] as! Bool; shareInvite = value["shareInvite"] as! String
        credentialMode = (value["credentialMode"] as! NSNumber).uint32Value
        credentialRequest = (value["credentialRequest"] as! NSNumber).uint64Value
        applying = false
    }
}
private struct EditorControlKey: LayoutValueKey { static let defaultValue: Int = 0 }
@available(macOS 15.0, iOS 18.0, *)
private struct EditorLayout: Layout {
    let presenter: EditorPresenter
    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize {
        CGSize(width: proposal.width ?? 900, height: proposal.height ?? 620)
    }
    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) {
        let measurements: [[String: Any]] = subviews.map { view in
            let measured = view.sizeThatFits(.unspecified)
            return ["id": view[EditorControlKey.self], "width": measured.width.isFinite ? measured.width : 160,
                    "height": measured.height.isFinite ? measured.height : 28]
        }
        let rectangles = presenter.rectangles(bounds.size, measurements)
        for view in subviews {
            guard let rect = rectangles.first(where: { ($0["id"] as! NSNumber).intValue == view[EditorControlKey.self] }) else { continue }
            let x = (rect["x"] as! NSNumber).doubleValue, y = (rect["y"] as! NSNumber).doubleValue
            let width = (rect["width"] as! NSNumber).doubleValue, height = (rect["height"] as! NSNumber).doubleValue
            view.place(at: CGPoint(x: bounds.minX+x,y: bounds.minY+y), anchor: .topLeading,
                       proposal: ProposedViewSize(width: width,height: height))
        }
    }
}
@available(macOS 15.0, iOS 18.0, *)
private struct NamedCaret: View {
    let text: String, peer: [String: Any]
    let lineHeight: CGFloat
    private var parts: [String] {
        String(text.unicodeScalars.prefix((peer["end"] as! NSNumber).intValue)).components(separatedBy: "\n")
    }
    var body: some View {
        VStack(alignment: .leading, spacing: 0) {
            if parts.count > 1 { Text(parts.dropLast().joined(separator: "\n")).fixedSize().hidden() }
            HStack(spacing: 0) {
                Text(parts.last ?? "").fixedSize().hidden()
                Rectangle().fill(.purple).frame(width: 2, height: lineHeight)
                    .overlay(alignment: .topLeading) {
                        Text(peer["name"] as! String).font(.caption2).foregroundStyle(.purple)
                            .padding(.horizontal, 2).background(.background).fixedSize().offset(x: 3)
                    }
            }
        }.allowsHitTesting(false).accessibilityHidden(true)
    }
}
@available(macOS 15.0, iOS 18.0, *)
private struct EditorDocument: View {
    @ObservedObject var presenter: EditorPresenter
    @State private var selection: TextSelection?
    @State private var lineHeight: CGFloat = 20
    private let font = Font.system(size: 16, design: .monospaced)
    var body: some View {
        GeometryReader { bounds in
            ScrollView([.horizontal,.vertical]) {
                ZStack(alignment: .topLeading) {
                    Text(presenter.text.isEmpty ? " " : presenter.text+" ").fixedSize().hidden()
                    TextField("", text: $presenter.text, selection: $selection, axis: .vertical)
                        .textFieldStyle(.plain).accessibilityLabel("Shared document")
                        .onChange(of: selection) { _, value in presenter.select(value) }
                    ForEach(Array(presenter.carets.enumerated()), id: \.offset) { _, peer in
                        NamedCaret(text: presenter.text, peer: peer, lineHeight: lineHeight)
                    }
                }
                .font(font).frame(minWidth: max(0,bounds.size.width-24),minHeight: max(0,bounds.size.height-24),alignment: .topLeading)
                .padding(12)
            }
        }.background(.background).overlay(Rectangle().stroke(.secondary.opacity(0.4)))
            .background { Text("M").font(font).hidden().background(GeometryReader { geometry in
                Color.clear.onAppear { lineHeight = geometry.size.height }
            }) }
            .disabled(!presenter.inRoom)
    }
}
@available(macOS 15.0, iOS 18.0, *)
struct EditorPanel: View {
    @ObservedObject var presenter: EditorPresenter
    var body: some View {
        EditorLayout(presenter: presenter) {
            Text("My ID: "+presenter.uid).textSelection(.enabled).layoutValue(key: EditorControlKey.self,value: 201)
            TextField("Host ID",text: $presenter.invite).textFieldStyle(.roundedBorder).disabled(presenter.inRoom)
                .layoutValue(key: EditorControlKey.self,value: 202)
            Button("Join") { presenter.action(203) }.disabled(!presenter.ready||presenter.inRoom).layoutValue(key: EditorControlKey.self,value: 203)
            Button("Undo") { presenter.action(204) }.disabled(!presenter.canUndo).layoutValue(key: EditorControlKey.self,value: 204)
            Button("Redo") { presenter.action(205) }.disabled(!presenter.canRedo).layoutValue(key: EditorControlKey.self,value: 205)
            EditorDocument(presenter: presenter).layoutValue(key: EditorControlKey.self,value: 206)
            Text(presenter.status).layoutValue(key: EditorControlKey.self,value: 207)
            TextField("Email",text:$presenter.accountInput).textFieldStyle(.roundedBorder).layoutValue(key:EditorControlKey.self,value:208)
            if !presenter.signedIn {
                EditorCredentialsField(presenter:presenter).layoutValue(key:EditorControlKey.self,value:209)
                Button("Sign in"){presenter.action(210)}.disabled(presenter.accountBusy).layoutValue(key:EditorControlKey.self,value:210)
                Button("Register"){presenter.action(211)}.disabled(presenter.accountBusy).layoutValue(key:EditorControlKey.self,value:211)
                Text("Password").layoutValue(key:EditorControlKey.self,value:216)
            } else {
                Button("Sign out"){presenter.action(212)}.disabled(presenter.accountBusy).layoutValue(key:EditorControlKey.self,value:212)
                Button("Create invite"){presenter.action(213)}.disabled(!presenter.inRoom || presenter.accountBusy).layoutValue(key:EditorControlKey.self,value:213)
            }
            Text(presenter.shareInvite).textSelection(.enabled).layoutValue(key:EditorControlKey.self,value:214)
            Text("Email").layoutValue(key:EditorControlKey.self,value:215)
        }.navigationTitle("SharedNode Editor")
    }
}
@available(macOS 15.0,iOS 18.0,*)
private struct EditorCredentialsField:View {
    @ObservedObject var presenter:EditorPresenter
    @State private var password=""
    var body:some View {
        SecureField("Password",text:$password).textFieldStyle(.roundedBorder).disabled(presenter.accountBusy)
            .onSubmit{presenter.action(210)}
            .onChange(of:presenter.credentialRequest){_,_ in presenter.submitCredentials(password)}
            .onChange(of:presenter.signedIn){_,signedIn in if signedIn {password=""}}
            .onDisappear{password=""}
    }
}
@available(macOS 15.0, iOS 18.0, *)
@main
struct SharedEditorApp: App {
    @StateObject private var presenter = EditorPresenter()
    @Environment(\.scenePhase) private var phase
    var body: some Scene {
        WindowGroup {
            EditorPanel(presenter: presenter).frame(minWidth: 360,minHeight: 300)
                .onAppear { presenter.start() }
                .onChange(of: phase) { _, value in if value != .active { presenter.checkpoint() } }
        }
        .commands {
            CommandGroup(replacing: .undoRedo) {
                Button("Undo") { presenter.action(204) }.keyboardShortcut("z").disabled(!presenter.canUndo)
                Button("Redo") { presenter.action(205) }.keyboardShortcut("z",modifiers:[.command,.shift]).disabled(!presenter.canRedo)
            }
        }
    }
}
