import SwiftUI

#if os(macOS)
import AppKit
#else
import UIKit
#endif

@available(macOS 15.0, iOS 18.0, *)
@main
struct BookOrdersApp: App {
    @StateObject private var presenter = BookOrdersPresenter()
#if os(macOS)
    @NSApplicationDelegateAdaptor(BookOrdersDelegate.self) private var delegate
#endif

    var body: some Scene {
        WindowGroup {
            BookOrdersView(presenter: presenter)
                .preferredColorScheme(presenter.theme == 1 ? .dark : .light)
#if os(macOS)
                .frame(minWidth: 850, minHeight: 520)
                .onAppear { delegate.presenter = presenter }
#endif
        }
    }
}

#if os(macOS)
@available(macOS 15.0, *)
private final class BookOrdersDelegate: NSObject, NSApplicationDelegate {
    weak var presenter: BookOrdersPresenter?
    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool { true }
    func applicationWillTerminate(_ notification: Notification) { presenter?.stop() }
}
#endif

@available(macOS 15.0, iOS 18.0, *)
private struct BookOrdersView: View {
    @ObservedObject var presenter: BookOrdersPresenter
    @State private var showTeam = false
    @State private var showNotices = false
    @State private var scrollPosition = ScrollPosition()

    var body: some View {
        VStack(spacing: 0) {
            header
            Divider()
            if presenter.ready { content }
            else { ProgressView().frame(maxWidth: .infinity, maxHeight: .infinity) }
            if !presenter.status.isEmpty {
                Text(presenter.status)
                    .font(.footnote).foregroundStyle(.secondary)
                    .frame(maxWidth: .infinity, alignment: .leading).padding(12)
            }
        }
        .sheet(isPresented: $showTeam) { TeamView(presenter: presenter) }
        .sheet(isPresented: $showNotices) { NoticesView(presenter: presenter) }
    }

    private var header: some View {
        HStack(spacing: 12) {
            VStack(alignment: .leading, spacing: 4) {
                Text(presenter.t("Book orders", "Заказы книг")).font(.title2.bold())
                HStack(spacing: 5) {
                    Circle().fill(presenter.flag("online") ? Color.green : Color.orange).frame(width: 7, height: 7)
                    Text(presenter.flag("online") ? presenter.t("Online", "В сети") : presenter.t("Offline", "Офлайн"))
                }.font(.caption).foregroundStyle(.secondary)
            }
            Spacer()
            Button { showTeam = true } label: {
                Image(systemName: "person.2").accessibilityLabel(presenter.t("Workspace", "Рабочее пространство"))
            }
            if presenter.isManager {
                Button { showNotices = true } label: {
                    Image(systemName: presenter.rows("notices").contains { !($0["read"] as? Bool ?? false) }
                          ? "bell.badge" : "bell")
                    .accessibilityLabel(presenter.t("Notifications", "Уведомления"))
                }
            }
            Menu {
                Picker(presenter.t("Language", "Язык"), selection: $presenter.language) {
                    Text("English").tag(0)
                    Text("Русский").tag(1)
                }
                Picker(presenter.t("Appearance", "Тема"), selection: $presenter.theme) {
                    Text(presenter.t("Light", "Светлая")).tag(0)
                    Text(presenter.t("Dark", "Тёмная")).tag(1)
                }
                if presenter.isManager {
                    Button(presenter.t("Load demo orders", "Загрузить демозаказы")) { presenter.submit(.loadDemo) }
                }
            } label: {
                Image(systemName: "ellipsis.circle").accessibilityLabel(presenter.t("Settings", "Настройки"))
            }
        }.padding(16)
    }

    @ViewBuilder private var content: some View {
#if os(macOS)
        HSplitView {
            browser.frame(minWidth: 460)
            OrderDetail(presenter: presenter).frame(minWidth: 355)
        }
#else
        if presenter.editing || presenter.current != nil {
            OrderDetail(presenter: presenter)
        } else {
            browser
        }
#endif
    }

    private var browser: some View {
        VStack(spacing: 0) {
            VStack(spacing: 8) {
                TextField(presenter.t("Search orders", "Поиск заказов"), text: $presenter.search)
                    .textFieldStyle(.roundedBorder)
                HStack {
                    Picker(presenter.t("Status", "Статус"), selection: $presenter.filter) {
                        Text(presenter.t("All", "Все")).tag(0)
                        Text(presenter.t("Pending", "Ожидает")).tag(1)
                        Text(presenter.t("Completed", "Завершён")).tag(2)
                    }.labelsHidden()
                    Picker(presenter.t("Sort", "Сортировка"), selection: $presenter.sort) {
                        Text(presenter.t("Newest", "Сначала новые")).tag(0)
                        Text(presenter.t("Oldest", "Сначала старые")).tag(1)
                        Text(presenter.t("Customer", "Покупатель")).tag(2)
                        Text(presenter.t("Amount", "Сумма")).tag(3)
                    }.labelsHidden()
                    Spacer()
                    Button { presenter.startEdit() } label: {
                        Label(presenter.t("New order", "Новый заказ"), systemImage: "plus")
                    }.buttonStyle(.borderedProminent)
                }
            }.padding(12)
#if os(macOS)
            desktopRow(customer: presenter.t("Customer", "Покупатель"),
                       platform: presenter.t("Sales channel", "Платформа"),
                       amount: presenter.t("Amount", "Сумма")) {
                Text(presenter.t("Status", "Статус"))
            }.font(.caption.bold()).foregroundStyle(.secondary).padding(.vertical, 6)
#endif
            Divider()
            if presenter.orders.isEmpty {
                ContentUnavailableView(presenter.t("No orders found", "Заказы не найдены"), systemImage: "books.vertical")
            } else {
                ScrollView {
                    LazyVStack(spacing: 0) {
                        ForEach(presenter.orders) { order in
                            VStack(spacing: 0) {
                                Button { presenter.select(order.id) } label: { orderRow(order) }
                                    .buttonStyle(.plain)
                                Divider().accessibilityHidden(true)
                            }.id(order.id)
                        }
                    }.scrollTargetLayout()
                }
                .scrollPosition($scrollPosition)
                .onScrollGeometryChange(for: Int.self) { geometry in
                    scrollOffset(geometry)
                } action: { _, offset in
                    if scrollPosition.isPositionedByUser { presenter.setScroll(offset) }
                }
                .onScrollPhaseChange { _, phase, context in
                    if phase == .idle && scrollPosition.isPositionedByUser {
                        presenter.setScroll(scrollOffset(context.geometry), finished: true)
                    }
                }
                .onAppear { scrollPosition.scrollTo(y: CGFloat(presenter.scroll)) }
                .onChange(of: presenter.string("workspace")) { _, _ in
                    scrollPosition.scrollTo(y: CGFloat(presenter.scroll))
                }
            }
        }
    }

    private func scrollOffset(_ geometry: ScrollGeometry) -> Int {
        let offset = (geometry.contentOffset.y + geometry.contentInsets.top).rounded()
        guard offset.isFinite else { return 0 }
        return Int(min(max(0, offset), CGFloat(Int32.max)))
    }

    private func orderRow(_ order: BookOrder) -> some View {
#if os(macOS)
        desktopRow(customer: order.customer, platform: order.platform,
                   amount: presenter.amount(order.amount) + " " + order.currency) {
            StatusBadge(completed: order.completed, presenter: presenter)
        }
        .padding(.vertical, 11)
        .background(presenter.selected == order.id ? Color.accentColor.opacity(0.17) : Color.clear)
        .contentShape(Rectangle())
#else
        VStack(alignment: .leading, spacing: 7) {
            HStack {
                Text(order.customer).font(.headline)
                Spacer()
                StatusBadge(completed: order.completed, presenter: presenter)
            }
            Text(order.books.joined(separator: " · ")).lineLimit(2)
            Text(order.platform + "  ·  " + presenter.amount(order.amount) + " " + order.currency)
                .foregroundStyle(.secondary).font(.subheadline)
        }.frame(maxWidth: .infinity, alignment: .leading).padding(16).contentShape(Rectangle())
#endif
    }

    private func desktopRow<Status: View>(customer: String, platform: String, amount: String,
                                         @ViewBuilder status: () -> Status) -> some View {
        HStack(spacing: 10) {
            Text(customer).lineLimit(1).frame(maxWidth: .infinity, alignment: .leading)
            Text(platform).lineLimit(1).frame(width: 105, alignment: .leading)
            Text(amount).lineLimit(1).frame(width: 105, alignment: .trailing)
            status().frame(width: 115, alignment: .leading)
        }.padding(.horizontal, 12)
    }
}

@available(macOS 15.0, iOS 18.0, *)
private struct StatusBadge: View {
    let completed: Bool
    let presenter: BookOrdersPresenter
    var body: some View {
        let color = completed ? Color.green : Color.orange
        Text(completed ? presenter.t("Completed", "Завершён") : presenter.t("Pending", "Ожидает"))
            .font(.caption.weight(.semibold)).foregroundStyle(.primary)
            .padding(.vertical, 4).padding(.horizontal, 8)
            .background(color.opacity(0.24), in: Capsule())
    }
}

@available(macOS 15.0, iOS 18.0, *)
private struct OrderDetail: View {
    @ObservedObject var presenter: BookOrdersPresenter
    @State private var confirmDelete = false

    var body: some View {
        if presenter.editing || presenter.current != nil {
            ScrollView {
                VStack(alignment: .leading, spacing: 15) {
#if os(iOS)
                    Button { presenter.select("") } label: {
                        Label(presenter.t("Orders", "Заказы"), systemImage: "chevron.left")
                    }
#endif
                    if presenter.editing { editor }
                    else if let order = presenter.current { details(order) }
                }.padding(16).frame(maxWidth: .infinity, alignment: .leading)
            }
        } else {
            ContentUnavailableView(presenter.t("Select an order", "Выберите заказ"), systemImage: "book.closed")
        }
    }

    private var editor: some View {
        VStack(alignment: .leading, spacing: 13) {
            Text(presenter.selected.isEmpty ? presenter.t("New order", "Новый заказ") : presenter.t("Edit order", "Редактирование заказа"))
                .font(.title2.bold())
            input("customer", "Customer", "Покупатель")
            input("email", "Email", "Электронная почта")
            input("books", "Books, one per line", "Книги, по одной на строку", multiline: true)
            input("platform", "Sales channel", "Платформа продаж")
            HStack(alignment: .top) {
                input("amount", "Amount", "Сумма")
                input("currency", "Currency", "Валюта")
            }
            if presenter.invalidAmount {
                Text(presenter.t("Enter a valid amount", "Введите корректную сумму")).foregroundStyle(.red)
            }
            input("assignee", "Assignee", "Ответственный")
            if presenter.number("version") >= 2 { input("reference", "Reference", "Номер или ссылка") }
            input("notes", "Notes", "Примечания", multiline: true)
            HStack {
                Button(presenter.t("Save order", "Сохранить заказ")) { presenter.save() }.buttonStyle(.borderedProminent)
                Button(presenter.t("Cancel", "Отмена")) { presenter.cancelEdit() }
            }
        }
    }

    private func input(_ key: String, _ english: String, _ russian: String, multiline: Bool = false) -> some View {
        DraftInput(presenter: presenter, key: key, title: presenter.t(english, russian), multiline: multiline)
    }

    private func details(_ order: BookOrder) -> some View {
        VStack(alignment: .leading, spacing: 12) {
            Text(order.customer).font(.title.bold())
            StatusBadge(completed: order.completed, presenter: presenter)
            Text(order.id).font(.caption.monospaced()).textSelection(.enabled).foregroundStyle(.secondary)
            detail(presenter.t("Email", "Электронная почта"), order.data["email"] as? String ?? "")
            detail(presenter.t("Books", "Книги"), order.books.joined(separator: "\n"))
            detail(presenter.t("Sales channel", "Платформа продаж"), order.platform)
            detail(presenter.t("Amount", "Сумма"), presenter.amount(order.amount) + " " + order.currency)
            detail(presenter.t("Assignee", "Ответственный"), order.assignee)
            detail(presenter.t("Created", "Создан"), presenter.date(order.data["createdAt"]))
            if order.completed { detail(presenter.t("Completed", "Завершён"), presenter.date(order.data["completedAt"])) }
            detail(presenter.t("Last edited by", "Последнее изменение"), order.data["lastAuthor"] as? String ?? "")
            if presenter.number("version") >= 2 {
                detail(presenter.t("Reference", "Номер или ссылка"), order.data["reference"] as? String ?? "")
            }
            detail(presenter.t("Notes", "Примечания"), order.data["notes"] as? String ?? "")
            HStack {
                Button(order.completed ? presenter.t("Reopen", "Открыть снова") : presenter.t("Complete", "Завершить")) {
                    presenter.submit(.setCompleted, ["id": order.id, "completed": !order.completed])
                }.buttonStyle(.borderedProminent)
                Button(presenter.t("Edit", "Редактировать")) { presenter.startEdit(order) }
                if presenter.isManager {
                    Button(presenter.t("Delete", "Удалить"), role: .destructive) { confirmDelete = true }
                }
            }
            Divider()
            Text(presenter.t("Order history", "История заказа")).font(.headline)
            let history = presenter.rows("history").filter { $0["id"] as? String == order.id }
            ForEach(history.indices, id: \.self) { index in
                let entry = history[index]
                Text(historyAction(entry["change"] as? Int ?? 0) + " · " + (entry["author"] as? String ?? ""))
                Text(presenter.date(entry["time"])).font(.caption).foregroundStyle(.secondary)
            }
        }.confirmationDialog(presenter.t("Delete this order?", "Удалить этот заказ?"), isPresented: $confirmDelete) {
            Button(presenter.t("Delete", "Удалить"), role: .destructive) {
                presenter.submit(.delete, ["id": order.id])
            }
        }
    }

    private func historyAction(_ value: Int) -> String {
        let english = ["Created", "Edited", "Completed", "Reopened", "Deleted", "Invited"]
        let russian = ["Создан", "Изменён", "Завершён", "Открыт снова", "Удалён", "Приглашён"]
        return english.indices.contains(value) ? presenter.t(english[value], russian[value]) : "—"
    }

    private func detail(_ title: String, _ value: String) -> some View {
        VStack(alignment: .leading, spacing: 3) {
            Text(title).font(.caption).foregroundStyle(.secondary)
            Text(value.isEmpty ? "—" : value).textSelection(.enabled)
        }
    }
}

@available(macOS 15.0, iOS 18.0, *)
private struct DraftInput: View {
    @ObservedObject var presenter: BookOrdersPresenter
    let key: String
    let title: String
    let multiline: Bool
    @State private var selection: TextSelection?
    @FocusState private var focused: Bool

    var body: some View {
        let value = Binding(get: { presenter.draft[key] ?? "" }, set: { presenter.setDraft($0, field: key) })
        VStack(alignment: .leading, spacing: 4) {
            Text(title).font(.caption).foregroundStyle(.secondary)
            TextField(title, text: value, selection: $selection, axis: multiline ? .vertical : .horizontal)
                .textFieldStyle(.roundedBorder)
                .focused($focused)
                .onChange(of: selection) { _, current in
                    guard focused, let current, case let .selection(range) = current.indices else { return }
                    presenter.setSelection(key, range)
                }
                .onChange(of: focused) { _, current in
                    if current && presenter.field != key {
                        let index = value.wrappedValue.endIndex
                        presenter.setSelection(key, index..<index)
                    }
                }
                .task {
                    guard presenter.field == key else { return }
                    let from = presenter.selectionStart
                    let to = presenter.selectionEnd
                    await Task.yield()
                    let text = value.wrappedValue
                    let start = safeIndex(from, in: text)
                    let end = safeIndex(max(from, to), in: text)
                    focused = true
                    selection = start == end ? TextSelection(insertionPoint: start) : TextSelection(range: start..<end)
                }
        }
    }

    private func safeIndex(_ offset: Int, in text: String) -> String.Index {
        var offset = min(max(offset, 0), text.utf16.count)
        while offset > 0 {
            let unit = text.utf16.index(text.utf16.startIndex, offsetBy: offset)
            if let index = String.Index(unit, within: text) { return index }
            offset -= 1
        }
        return text.startIndex
    }
}

@available(macOS 15.0, iOS 18.0, *)
private struct TeamView: View {
    @ObservedObject var presenter: BookOrdersPresenter
    @Environment(\.dismiss) private var dismiss
    @State private var endpoint = ""
    @State private var name = ""
    @State private var role = 0
    @State private var invitation = ""

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 15) {
                HStack {
                    Text(presenter.t("Workspace", "Рабочее пространство")).font(.title2.bold())
                    Spacer()
                    Button(presenter.t("Done", "Готово")) { dismiss() }
                }
                Text(presenter.t("Your Æther ID", "Ваш идентификатор Æther")).font(.headline)
                HStack {
                    Text(presenter.string("endpoint")).font(.caption.monospaced()).textSelection(.enabled)
                    Spacer()
                    Button(presenter.t("Copy", "Копировать")) { presenter.copy(presenter.string("endpoint")) }
                        .disabled(presenter.string("endpoint").isEmpty)
                }
                Text(presenter.t("Members", "Участники")).font(.headline)
                let members = presenter.rows("members")
                ForEach(members.indices, id: \.self) { index in
                    let member = members[index]
                    HStack {
                        Text(member["name"] as? String ?? "")
                        Spacer()
                        Text(roleName(member["role"] as? Int ?? 0)).foregroundStyle(.secondary)
                    }
                }
                if presenter.canInvite {
                    Divider()
                    Text(presenter.t("Invite a participant", "Пригласить участника")).font(.headline)
                    TextField(presenter.t("Recipient Æther ID", "Идентификатор Æther участника"), text: $endpoint)
                    TextField(presenter.t("Name", "Имя"), text: $name)
                    Picker(presenter.t("Role", "Роль"), selection: $role) {
                        Text(roleName(0)).tag(0)
                        Text(roleName(1)).tag(1)
                    }
                    Button(presenter.t("Create invitation", "Создать приглашение")) {
                        presenter.submit(.invite, ["endpoint": endpoint.trimmingCharacters(in: .whitespacesAndNewlines),
                                                    "name": name, "role": role])
                    }.buttonStyle(.borderedProminent).disabled(endpoint.isEmpty || name.isEmpty)
                    if !presenter.string("invite").isEmpty {
                        Button(presenter.t("Copy invitation", "Копировать приглашение")) { presenter.copy(presenter.string("invite")) }
                    }
                }
                Divider()
                Text(presenter.t("Join a workspace", "Войти в рабочее пространство")).font(.headline)
                TextField(presenter.t("Invitation", "Приглашение"), text: $invitation)
                Button(presenter.t("Join", "Войти")) {
                    presenter.submit(.join, ["invite": invitation.trimmingCharacters(in: .whitespacesAndNewlines)])
                }.disabled(invitation.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)
                if !presenter.status.isEmpty {
                    Text(presenter.status).font(.footnote).foregroundStyle(.secondary)
                }
                let history = presenter.rows("history")
                if !history.isEmpty {
                    Divider()
                    Text(presenter.t("Workspace activity", "История рабочего пространства")).font(.headline)
                    ForEach(history.indices, id: \.self) { index in
                        let entry = history[index]
                        VStack(alignment: .leading, spacing: 4) {
                            Text((entry["detail"] as? String ?? "") + " · " + (entry["author"] as? String ?? ""))
                            Text(presenter.date(entry["time"])).font(.caption).foregroundStyle(.secondary)
                        }
                    }
                }
            }.textFieldStyle(.roundedBorder).padding(20).frame(maxWidth: .infinity, alignment: .leading)
        }
#if os(macOS)
        .frame(width: 520, height: 620)
#endif
    }

    private func roleName(_ value: Int) -> String {
        value == 1 ? presenter.t("Manager", "Менеджер") : presenter.t("Employee", "Сотрудник")
    }
}

@available(macOS 15.0, iOS 18.0, *)
private struct NoticesView: View {
    @ObservedObject var presenter: BookOrdersPresenter
    @Environment(\.dismiss) private var dismiss
    var body: some View {
        VStack(alignment: .leading) {
            HStack {
                Text(presenter.t("Notifications", "Уведомления")).font(.title2.bold())
                Spacer()
                Button(presenter.t("Done", "Готово")) { dismiss() }
            }.padding(16)
            let notices = presenter.rows("notices")
            if notices.isEmpty {
                ContentUnavailableView(presenter.t("No notifications", "Уведомлений нет"), systemImage: "bell")
            } else {
                List(notices.indices, id: \.self) { index in
                    let notice = notices[index]
                    Button {
                        if let id = notice["id"] as? String { presenter.submit(.readNotice, ["id": id]) }
                        if let order = notice["orderId"] as? String { presenter.select(order) }
                        dismiss()
                    } label: {
                        VStack(alignment: .leading, spacing: 4) {
                            Text(notice["customer"] as? String ?? "")
                                .fontWeight((notice["read"] as? Bool ?? false) ? .regular : .semibold)
                            Text(presenter.t("Completed by ", "Завершил(а) ") + (notice["author"] as? String ?? ""))
                            Text(presenter.date(notice["time"])).font(.caption).foregroundStyle(.secondary)
                        }.frame(maxWidth: .infinity, alignment: .leading).contentShape(Rectangle())
                    }.buttonStyle(.plain)
                }
            }
        }
#if os(macOS)
        .frame(width: 480, height: 520)
#endif
    }
}
