import SwiftUI

#if os(macOS)
import AppKit
#else
import UIKit
#endif

typealias Fields = [String: Any]

struct BookOrder: Identifiable {
    let data: Fields
    var id: String { data["id"] as? String ?? "" }
    var customer: String { data["customer"] as? String ?? "" }
    var platform: String { data["platform"] as? String ?? "" }
    var currency: String { data["currency"] as? String ?? "" }
    var assignee: String { data["assignee"] as? String ?? "" }
    var books: [String] { data["books"] as? [String] ?? [] }
    var amount: Int64 { (data["amountMinor"] as? NSNumber)?.int64Value ?? 0 }
    var completed: Bool { data["completed"] as? Bool ?? false }
}

enum BookAction: Int {
    case create, edit, delete, setCompleted, invite, join, readNotice, loadDemo
}

@available(macOS 15.0, iOS 18.0, *)
final class BookOrdersPresenter: ObservableObject {
    @Published private(set) var snapshot = Fields()
    @Published var search = "" { didSet { persist() } }
    @Published var filter = 0 { didSet { persist() } }
    @Published var sort = 0 { didSet { persist() } }
    @Published var theme = 0 { didSet { persist() } }
    @Published var language = 0 { didSet { persist() } }
    @Published private(set) var selected = ""
    @Published private(set) var editing = false
    @Published var draft = [String: String]()
    @Published var invalidAmount = false

    private var bridge: ATBookOrdersBridge?
    private var initialLoad = true
    private var restoring = false
    private(set) var scroll = 0
    private var workspace = ""
    private(set) var field = ""
    private(set) var selectionStart = 0
    private(set) var selectionEnd = 0
    private var base = Fields()
    private var restoredDraft = Fields()
    private var pendingSave = false

    init() {
        let args = CommandLine.arguments
        func value(_ option: String) -> String? {
            guard let index = args.firstIndex(of: option), index + 1 < args.count else { return nil }
            return args[index + 1]
        }
        let defaultProfile = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
            .appendingPathComponent("AppTraverse/BookOrders").path
        bridge = ATBookOrdersBridge(profile: value("--profile") ?? defaultProfile,
                                    name: value("--name") ?? "Manager",
                                    online: !args.contains("--offline"),
                                    version: value("--version").flatMap(Int.init) ?? 2) { [weak self] in
            self?.refresh()
        }
        refresh()
    }

    var ready: Bool { flag("ready") }
    var canInvite: Bool { flag("canInvite") }
    var isManager: Bool { number("role") == 1 }
    var orders: [BookOrder] { rows("visibleOrders").map { BookOrder(data: $0) } }
    var current: BookOrder? { rows("orders").map { BookOrder(data: $0) }.first { $0.id == selected } }
    var status: String {
        switch string("status") {
        case "profile-in-use": return t("This profile is already in use.", "Этот профиль уже открыт.")
        case "save-failed": return t("Could not save the workspace.", "Не удалось сохранить рабочее пространство.")
        case "load-failed": return t("Could not open the profile.", "Не удалось открыть профиль.")
        case "joined": return t("Workspace joined.", "Вы вошли в рабочее пространство.")
        case "waiting-for-host": return t("Waiting for the workspace owner.", "Ожидание владельца рабочего пространства.")
        case "identity-required": return t("An Æther identity is required.", "Требуется идентификатор Æther.")
        case "invalid-invite": return t("Check the invitation and recipient ID.", "Проверьте приглашение и идентификатор участника.")
        case "workspace-in-use": return t("This profile already belongs to a workspace.", "Этот профиль уже привязан к рабочему пространству.")
        case "permission-denied": return t("Your role cannot perform this action.", "У вашей роли нет доступа к этому действию.")
        case "member-already-invited": return t("This member already has a role.", "Роль участника уже задана.")
        case "invite-failed": return t("Could not create the invitation.", "Не удалось создать приглашение.")
        case "invite-ready": return t("Invitation ready to copy.", "Приглашение готово к копированию.")
        case "invalid-input": return t("Check the data and required fields.", "Проверьте данные и обязательные поля.")
        case "edit-failed": return t("Could not save the change.", "Не удалось сохранить изменение.")
        case "identity-mismatch": return t("The Æther identity differs from the saved identity.", "Идентификатор Æther отличается от сохранённого.")
        case "sync-failed": return t("Synchronization stopped after an error.", "Синхронизация остановлена из-за ошибки.")
        default: return string("status")
        }
    }

    func t(_ english: String, _ russian: String) -> String { language == 1 ? russian : english }
    func flag(_ key: String) -> Bool { snapshot[key] as? Bool ?? false }
    func string(_ key: String) -> String { snapshot[key] as? String ?? "" }
    func number(_ key: String) -> Int { (snapshot[key] as? NSNumber)?.intValue ?? 0 }
    func rows(_ key: String) -> [Fields] { snapshot[key] as? [Fields] ?? [] }
    func amount(_ value: Int64) -> String { bridge?.formatAmount(value) ?? "" }
    func date(_ value: Any?) -> String {
        guard let number = value as? NSNumber, number.int64Value != 0 else { return "—" }
        return bridge?.formatDate(number.int64Value) ?? ""
    }

    func submit(_ action: BookAction, _ fields: Fields = [:]) {
        bridge?.submit(action.rawValue, fields: fields)
    }

    func select(_ id: String) {
        guard selected != id || editing else { return }
        selected = id
        clearEditor()
        persist()
    }

    func setScroll(_ value: Int, finished: Bool = false) {
        guard scroll != value, finished || abs(scroll - value) >= 8 else { return }
        scroll = value
        persist()
    }

    func startEdit(_ order: BookOrder? = nil) {
        selected = order?.id ?? ""
        base = order?.data ?? [:]
        restoredDraft = base
        draft = textFields(base)
        field = "customer"
        selectionStart = 0
        selectionEnd = 0
        invalidAmount = false
        editing = true
        persist()
    }

    func cancelEdit() {
        clearEditor()
        persist()
    }

    func setDraft(_ value: String, field key: String) {
        draft[key] = value
        if key == "amount" { invalidAmount = false }
        persist()
    }

    func setSelection(_ key: String, _ range: Range<String.Index>?) {
        let text = draft[key] ?? ""
        let start = range?.lowerBound.utf16Offset(in: text) ?? selectionStart
        let end = range?.upperBound.utf16Offset(in: text) ?? selectionEnd
        guard field != key || selectionStart != start || selectionEnd != end else { return }
        field = key
        selectionStart = start
        selectionEnd = end
        persist()
    }

    func save() {
        guard let minor = bridge?.parseAmount(draft["amount"] ?? "") else {
            invalidAmount = true
            return
        }
        let order = orderDraft(minor: minor)
        pendingSave = true
        submit(selected.isEmpty ? .create : .edit, ["order": order, "before": base, "id": selected])
    }

    func copy(_ value: String) {
#if os(macOS)
        NSPasteboard.general.clearContents()
        NSPasteboard.general.setString(value, forType: .string)
#else
        UIPasteboard.general.string = value
#endif
    }

    func stop() { bridge?.stop() }

    private func textFields(_ order: Fields) -> [String: String] {
        var result: [String: String] = [:]
        for key in ["customer", "email", "platform", "currency", "notes", "assignee", "reference"] {
            result[key] = order[key] as? String ?? ""
        }
        if order.isEmpty { result["currency"] = "USD" }
        result["books"] = (order["books"] as? [String] ?? []).joined(separator: "\n")
        result["amount"] = amount((order["amountMinor"] as? NSNumber)?.int64Value ?? 0)
        return result
    }

    private func orderDraft(minor: NSNumber?) -> Fields {
        var result = restoredDraft
        for (key, value) in draft { result[key] = value }
        if let minor { result["amountMinor"] = minor }
        result["id"] = selected
        result["books"] = (draft["books"] ?? "").components(separatedBy: .newlines)
            .map { $0.trimmingCharacters(in: .whitespacesAndNewlines) }.filter { !$0.isEmpty }
        return result
    }

    private func clearEditor() {
        pendingSave = false
        editing = false
        draft = [:]
        base = [:]
        restoredDraft = [:]
        field = ""
        selectionStart = 0
        selectionEnd = 0
        invalidAmount = false
    }

    private func persist() {
        guard !initialLoad && !restoring else { return }
        let minor = bridge?.parseAmount(draft["amount"] ?? "")
        bridge?.savePreferences(["selected": selected, "search": search, "field": field,
                                 "filter": filter, "sort": sort, "theme": theme, "language": language,
                                 "scroll": scroll, "selectionStart": selectionStart, "selectionEnd": selectionEnd,
                                 "editing": editing, "draft": editing ? orderDraft(minor: minor) : [:]])
    }

    private func refresh() {
        guard let value = bridge?.snapshot() else { return }
        snapshot = value
        guard ready, let preferences = value["preferences"] as? Fields else { return }
        let activeWorkspace = string("workspace")
        if initialLoad || activeWorkspace != workspace {
            restoring = true
            workspace = activeWorkspace
            clearEditor()
            search = preferences["search"] as? String ?? ""
            filter = preferences["filter"] as? Int ?? 0
            sort = preferences["sort"] as? Int ?? 0
            theme = preferences["theme"] as? Int ?? 0
            language = preferences["language"] as? Int ?? 0
            selected = preferences["selected"] as? String ?? ""
            editing = preferences["editing"] as? Bool ?? false
            field = preferences["field"] as? String ?? ""
            selectionStart = preferences["selectionStart"] as? Int ?? 0
            selectionEnd = preferences["selectionEnd"] as? Int ?? 0
            scroll = preferences["scroll"] as? Int ?? 0
            if editing {
                base = current?.data ?? [:]
                restoredDraft = preferences["draft"] as? Fields ?? base
                draft = textFields(restoredDraft)
            }
            initialLoad = false
            restoring = false
        } else if pendingSave, !(preferences["editing"] as? Bool ?? true), !editing || string("status").isEmpty {
            selected = preferences["selected"] as? String ?? selected
            clearEditor()
        } else if !editing, !selected.isEmpty, current == nil {
            selected = ""
        }
    }
}
