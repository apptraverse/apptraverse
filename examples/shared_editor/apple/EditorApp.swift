import SwiftUI
import ImageIO
#if os(macOS)
import AppKit
#else
import UIKit
#endif

@available(macOS 15.0, iOS 18.0, *)
final class EditorPresenter: ObservableObject {
    @Published var text = "" { didSet {
        if !applying { sequence += 1; bridge.edit(text, revision: revision, sequence: sequence) }
    } }
    @Published var invite = "" { didSet { if !applying { bridge.editInvite(invite) } } }
    @Published var accountInput = "" { didSet { if !applying { bridge.editAccount(accountInput) } } }
    @Published var credentialRequest: UInt64 = 0
    @Published var joinRequest: UInt64 = 0
    @Published var signedIn = false
    @Published var accountBusy = false
    private var copied:UInt64=0
    @Published var localeInput="ru" {didSet{if !applying{bridge.selectChoice(218,value:localeInput)}}}
    @Published var releaseInput="1" {didSet{if !applying{bridge.selectChoice(222,value:releaseInput)}}}
    @Published var title="SharedNode Editor"
    @Published var updatesEnabled=false
    @Published var diagnosticsEnabled=false
    @Published var prefabReady=false
    @Published var prefabLabel=""{didSet{if !applying{bridge.editPrefabLabel(prefabLabel)}}}
    @Published var loaded=false
    @Published var labels:[String:String]=[:]
    @Published var controls:[String:[String:Any]]=[:]
    @Published var buttons:[String:[String:Any]]=[:]
    @Published var choices:[String:[String:Any]]=[:]
    @Published var logo:CGImage?
    private var logoBytes=""
    private var credentialMode: UInt32 = 0
    @Published var uid = ""
    @Published var status = "Opening editor…"
    @Published var inRoom = false
    @Published var ready = false
    @Published var canUndo = false
    @Published var canRedo = false
    @Published var carets: [[String: Any]] = []
    var revision: UInt64 = 0
    private var sequence: UInt64 = 0
    private var applying = false
    private var bridge: ATEditorBridge!
    lazy var push=EditorPush(register:{[weak self] in self?.bridge.registerApplePushToken($0)})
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
        bridge.configurePush(value("--push-service") ?? ProcessInfo.processInfo.environment["APPTRAVERSE_EDITOR_PUSH_UID"] ?? "")
        bridge.configureGooglePython(value("--google-python") ?? ProcessInfo.processInfo.environment["APPTRAVERSE_EDITOR_GOOGLE_PYTHON"] ?? "",helper:value("--google-helper") ?? ProcessInfo.processInfo.environment["APPTRAVERSE_EDITOR_GOOGLE_HELPER"] ?? "")
        if let capture=value("--capture-ui"){bridge.setCapturePath(capture)}
        bridge.configureUpdates(withInstallation:value("--install") ?? "",store:value("--store") ?? "",provider:value("--provider") ?? "")
        start()
    }
    func start() { if !bridge.start() { status = "Could not open editor profile" } else {push.start()} }
    func stop() { bridge.stop() }
#if os(macOS)
    func attachWindow(_ window:NSWindow){bridge.attachWindow(window)}
    func observeEnvironment(){bridge.observeEnvironment()}
#else
    func observeMobileSettings(_ settings:ATIosDeviceSettings){bridge.observeMobileSettings(settings)}
    func reportMobileViewport(_ size:CGSize){
        guard size.width.isFinite,size.height.isFinite,size.width>=1,size.height>=1,
              size.width<=CGFloat(Int32.max),size.height<=CGFloat(Int32.max) else{return}
        bridge.reportMobileViewport(width:Int32(size.width.rounded()),height:Int32(size.height.rounded()))
    }
#endif
    func checkpoint() { bridge.checkpoint { [weak self] ok in if !ok { self?.status = "Could not save editor replica" } } }
    func action(_ value: UInt32) { bridge.action(value) }
    func submitCredentials(_ password: String) { bridge.submitCredentials(credentialMode,password: password) }
    func submitPrivateJoin(_ invitation:String){bridge.submitPrivateJoin(invitation)}
    func label(_ id:Int)->String {labels[String(id)]!}
    func text(_ id:Int)->String {controls[String(id)]!["text"] as! String}
    func accessible(_ id:Int)->String {controls[String(id)]!["accessible"] as! String}
    func enabled(_ id:Int)->Bool {buttons[String(id)]!["enabled"] as! Bool}
    func controlVisible(_ id:Int)->Bool {controls[String(id)]!["visible"] as! Bool}
    func select(_ value: TextSelection?) {
        guard !applying, let value else { return }
        if case let .selection(range) = value.indices {
            guard let start=range.lowerBound.samePosition(in:text.unicodeScalars),let end=range.upperBound.samePosition(in:text.unicodeScalars) else{return}
            bridge.selection(UInt64(text.unicodeScalars.distance(from:text.unicodeScalars.startIndex,to:start)),
                end: UInt64(text.unicodeScalars.distance(from:text.unicodeScalars.startIndex,to:end)), revision: revision)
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
        accountBusy = value["accountBusy"] as! Bool
        credentialMode = (value["credentialMode"] as! NSNumber).uint32Value
        credentialRequest = (value["credentialRequest"] as! NSNumber).uint64Value
        joinRequest=(value["joinRequest"] as! NSNumber).uint64Value
        labels=value["labels"] as! [String:String];controls=value["controls"] as! [String:[String:Any]];buttons=value["buttons"] as! [String:[String:Any]]
        choices=value["choices"] as! [String:[String:Any]]
        title=value["title"] as! String;updatesEnabled=value["updatesEnabled"] as! Bool
        diagnosticsEnabled=value["diagnosticsEnabled"] as! Bool
        prefabReady=value["prefabReady"] as! Bool
        if prefabReady{prefabLabel=controls["232"]!["text"] as! String}
        localeInput=value["localeInput"] as! String;releaseInput=value["releaseInput"] as! String
        let encoded=value["logo"] as! String
        if encoded != logoBytes {
            logoBytes=encoded;logo=nil
            if let bytes=Data(base64Encoded:encoded),let source=CGImageSourceCreateWithData(bytes as CFData,nil){logo=CGImageSourceCreateImageAtIndex(source,0,nil)}
        }
        loaded=true
        applying = false
        let requestedCopy=(value["copyRequest"] as! NSNumber).uint64Value
        if requestedCopy != copied{copied=requestedCopy;bridge.copyPrivateInvitation()}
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
        let count=min(text.unicodeScalars.count,(peer["end"] as! NSNumber).intValue)
        let end=text.unicodeScalars.index(text.unicodeScalars.startIndex,offsetBy:count)
        return String(text[..<end]).components(separatedBy:"\n")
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
                        .textFieldStyle(.plain).accessibilityLabel(presenter.accessible(206))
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
        if presenter.loaded {EditorLayout(presenter: presenter) {
            Text("My ID: "+presenter.uid).textSelection(.enabled).layoutValue(key: EditorControlKey.self,value: 201)
            EditorJoinField(presenter:presenter).layoutValue(key: EditorControlKey.self,value: 202)
            Button(presenter.label(203)) { presenter.action(203) }.disabled(!presenter.enabled(203)).layoutValue(key: EditorControlKey.self,value: 203)
            Button(presenter.label(204)) { presenter.action(204) }.disabled(!presenter.enabled(204)).layoutValue(key: EditorControlKey.self,value: 204)
            Button(presenter.label(205)) { presenter.action(205) }.disabled(!presenter.enabled(205)).layoutValue(key: EditorControlKey.self,value: 205)
            EditorDocument(presenter: presenter).layoutValue(key: EditorControlKey.self,value: 206)
            Text(presenter.status).layoutValue(key: EditorControlKey.self,value: 207)
            if presenter.controlVisible(208) {
                TextField(presenter.accessible(208),text:$presenter.accountInput).textFieldStyle(.roundedBorder).layoutValue(key:EditorControlKey.self,value:208)
                Text(presenter.text(215)).layoutValue(key:EditorControlKey.self,value:215)
            }
            if !presenter.signedIn {
                EditorCredentialsField(presenter:presenter).layoutValue(key:EditorControlKey.self,value:209)
                Button(presenter.label(210)){presenter.action(210)}.disabled(!presenter.enabled(210)).layoutValue(key:EditorControlKey.self,value:210)
                Button(presenter.label(211)){presenter.action(211)}.disabled(!presenter.enabled(211)).layoutValue(key:EditorControlKey.self,value:211)
                Text(presenter.text(216)).layoutValue(key:EditorControlKey.self,value:216)
            } else {
                Button(presenter.label(212)){presenter.action(212)}.disabled(!presenter.enabled(212)).layoutValue(key:EditorControlKey.self,value:212)
                Button(presenter.label(213)){presenter.action(213)}.disabled(!presenter.enabled(213)).layoutValue(key:EditorControlKey.self,value:213)
            }
            Button(presenter.label(235)){presenter.action(235)}.disabled(!presenter.enabled(235)).layoutValue(key:EditorControlKey.self,value:235)
            Button(presenter.label(214)){presenter.action(214)}.disabled(!presenter.enabled(214)).layoutValue(key:EditorControlKey.self,value:214)
            if let logo=presenter.logo{Image(decorative:logo,scale:1).resizable().scaledToFit().frame(width:64,height:64).layoutValue(key:EditorControlKey.self,value:217)}
            if presenter.updatesEnabled{
                Picker(presenter.choices["218"]!["label"] as! String,selection:$presenter.localeInput){
                    ForEach(Array((presenter.choices["218"]!["rows"] as! [[String:String]]).enumerated()),id:\.offset){_,row in Text(row["label"]!).tag(row["value"]!)}
                }.layoutValue(key:EditorControlKey.self,value:218)
                Picker(presenter.choices["222"]!["label"] as! String,selection:$presenter.releaseInput){
                    ForEach(Array((presenter.choices["222"]!["rows"] as! [[String:String]]).enumerated()),id:\.offset){_,row in Text(row["label"]!).tag(row["value"]!)}
                }.layoutValue(key:EditorControlKey.self,value:222)
                ForEach([219,220,221,223,224,225,226,227],id:\.self){id in
                    Button(presenter.label(id)){presenter.action(UInt32(id))}.disabled(!presenter.enabled(id)).layoutValue(key:EditorControlKey.self,value:id)
                }
                Text(presenter.text(228)).layoutValue(key:EditorControlKey.self,value:228)
            }
            if presenter.diagnosticsEnabled{
                ForEach([229,230,231,234],id:\.self){id in
                    Button(presenter.label(id)){presenter.action(UInt32(id))}.disabled(!presenter.enabled(id)).layoutValue(key:EditorControlKey.self,value:id)
                }
            }
            if presenter.prefabReady{
                TextField(presenter.accessible(232),text:$presenter.prefabLabel).textFieldStyle(.roundedBorder).layoutValue(key:EditorControlKey.self,value:232)
                Text(presenter.text(233)).layoutValue(key:EditorControlKey.self,value:233)
            }
        }.navigationTitle(presenter.title)}else{ProgressView()}
    }
}
@available(macOS 15.0,iOS 18.0,*)
private struct EditorJoinField:View{
    @ObservedObject var presenter:EditorPresenter
    @State private var invitation=""
    var body:some View{
        SecureField(presenter.accessible(202),text:$invitation).textFieldStyle(.roundedBorder).disabled(presenter.inRoom)
            .onSubmit{presenter.action(203)}
            .onChange(of:presenter.joinRequest){_,_ in presenter.submitPrivateJoin(invitation)}
            .onChange(of:presenter.inRoom){_,joined in if joined{invitation=""}}
            .onDisappear{invitation=""}
    }
}
@available(macOS 15.0,iOS 18.0,*)
private struct EditorCredentialsField:View {
    @ObservedObject var presenter:EditorPresenter
    @State private var password=""
    var body:some View {
        SecureField(presenter.accessible(209),text:$password).textFieldStyle(.roundedBorder).disabled(presenter.accountBusy)
            .onSubmit{presenter.action(210)}
            .onChange(of:presenter.credentialRequest){_,_ in presenter.submitCredentials(password)}
            .onChange(of:presenter.signedIn){_,signedIn in if signedIn {password=""}}
            .onDisappear{password=""}
    }
}
@available(macOS 15.0, iOS 18.0, *)
@main
struct SharedEditorApp: App {
#if os(macOS)
    @NSApplicationDelegateAdaptor(EditorApplicationDelegate.self) private var delegate
#else
    @UIApplicationDelegateAdaptor(EditorApplicationDelegate.self) private var delegate
#endif
    @StateObject private var presenter = EditorPresenter()
    @Environment(\.scenePhase) private var phase
    var body: some Scene {
        WindowGroup {
            EditorEnvironmentBoundary(presenter:presenter).frame(minWidth: 360,minHeight: 300)
                .onAppear{delegate.presenter=presenter}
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

@available(macOS 15.0,iOS 18.0,*)
private struct EditorEnvironmentBoundary:View{
    @ObservedObject var presenter:EditorPresenter
    @Environment(\.displayScale) private var displayScale
    @Environment(\.colorScheme) private var scheme
    @Environment(\.colorSchemeContrast) private var contrast
    @Environment(\.accessibilityReduceMotion) private var reducedMotion
    @Environment(\.accessibilityVoiceOverEnabled) private var voiceOver
    @ScaledMetric(relativeTo:.body) private var bodyTextScale=1.0
    private var settings:EditorDeviceSettings{
        EditorDeviceSettings(displayScale:displayScale,bodyTextScale:bodyTextScale,
            dark:scheme == .dark,highContrast:contrast == .increased,
            reducedMotion:reducedMotion,voiceOver:voiceOver)
    }
    var body:some View{
        GeometryReader{geometry in
            EditorPanel(presenter:presenter)
#if os(macOS)
                .background(EditorWindowAttachment(presenter:presenter))
                .onAppear{presenter.observeEnvironment()}
                .onChange(of:settings){_,_ in presenter.observeEnvironment()}
#else
                .onAppear{presenter.observeMobileSettings(settings.native);presenter.reportMobileViewport(geometry.size)}
                .onChange(of:settings){_,value in presenter.observeMobileSettings(value.native)}
                .onChange(of:geometry.size){_,value in presenter.reportMobileViewport(value)}
#endif
        }
    }
}
private struct EditorDeviceSettings:Equatable{
    let displayScale:Double,bodyTextScale:Double
    let dark:Bool,highContrast:Bool,reducedMotion:Bool,voiceOver:Bool
#if os(iOS)
    var native:ATIosDeviceSettings{
        ATIosDeviceSettings(displayScale:displayScale,bodyTextScale:bodyTextScale,
            dark:dark,highContrast:highContrast,reducedMotion:reducedMotion,voiceOver:voiceOver)
    }
#endif
}
#if os(macOS)
@available(macOS 15.0,*)
private struct EditorWindowAttachment:NSViewRepresentable{
    let presenter:EditorPresenter
    func makeNSView(context:Context)->Probe{Probe(presenter:presenter)}
    func updateNSView(_ view:Probe,context:Context){}
    final class Probe:NSView{
        weak var presenter:EditorPresenter?
        init(presenter:EditorPresenter){self.presenter=presenter;super.init(frame:.zero)}
        required init?(coder:NSCoder){fatalError("Window attachments are not decoded")}
        override func hitTest(_ point:NSPoint)->NSView?{nil}
        override func viewDidMoveToWindow(){
            super.viewDidMoveToWindow()
            DispatchQueue.main.async{[weak self] in
                guard let self,let window=self.window else{return}
                self.presenter?.attachWindow(window)
            }
        }
    }
}
#endif
