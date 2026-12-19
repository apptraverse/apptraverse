import AppKit
import Combine
import Foundation
import SwiftUI
import UserNotifications
import AppTraverseMacUI
@_exported import AppTraverseCalendarMacBridge

private final class CalendarContent: ObservableObject {
    @Published var state: ATMacCalendarState?
}

public final class CalendarMacDesktop: NSObject, ObservableObject, UNUserNotificationCenterDelegate {
    public let objectWillChange = ObservableObjectPublisher()
    private let content = CalendarContent()
    public var state: ATMacCalendarState? { content.state }
    private var nativeHost: MacApplicationHost!
    public var host: MacApplicationHost { nativeHost }
    private var application: ATMacCalendarApplication!
    private var clock: Timer?
    private var resizeObservers: [UInt64: NSObjectProtocol] = [:]
    private var activateMain = false
    private var reminderInFlight = false
    private var deliveredReminder: UInt64 = 0
    private var nextReminderAttempt = Date.distantPast
    private let notifications: UNUserNotificationCenter?

    public init(profileDirectory: String? = nil, enablesNotifications: Bool = false) {
        notifications = enablesNotifications ? .current() : nil
        super.init()
        ATRegisterMacCalendarApplication()
        application = ATMacCalendarApplication(profileDirectory: profileDirectory) { [weak self] value in
            self?.apply(value)
        }
        nativeHost = MacApplicationHost { [application = application!] delegate in
            application.makeBridge(delegate)
        }
        host.nativeWindowDidBind = { [weak self] token, window in
            self?.observeWindow(window, token: token)
        }
        host.willStopSession = { [weak self] in self?.stopClock() }
        notifications?.delegate = self
    }

    deinit {
        clock?.invalidate()
        for token in resizeObservers.values { NotificationCenter.default.removeObserver(token) }
    }

    public func selectSetting(_ setting: Int, value: Int) { application.selectSetting(setting, value: value) }
    public func windowAction(_ action: Int) { application.windowAction(action) }
    fileprivate func choose(_ choice: ATMacCalendarChoice, index: Int) { application.choose(choice.identity, item: index) }
    fileprivate func reportTopRow(_ row: UInt64) { application.setTopRow(row) }

    public func showCalendar() {
        if let state, state.mainVisible {
            host.setWindowVisible(true, token: state.mainToken, activate: true)
        } else {
            activateMain = true
            windowAction(0)
        }
    }

    var russian: Bool { state?.language == 1 }
    func localized(_ english: String, _ russian: String) -> String { self.russian ? russian : english }

    private func apply(_ value: ATMacCalendarState) {
        let previous = state
        objectWillChange.send()
        content.state = value
        if previous == nil {
            installContent(value)
            let timer = Timer(timeInterval: 1, repeats: true) { [weak self] _ in self?.application.tick() }
            RunLoop.main.add(timer, forMode: .common)
            clock = timer
        }
        if previous?.mainVisible != value.mainVisible {
            host.setWindowVisible(value.mainVisible, token: value.mainToken, activate: activateMain)
            activateMain = false
        }
        if previous?.widgetVisible != value.widgetVisible {
            host.setWindowVisible(value.widgetVisible, token: value.widgetToken)
        }
        if previous?.pinned != value.pinned {
            host.nativeWindow(for: value.widgetToken)?.level = value.pinned ? .floating : .normal
        }
        presentReminder(value)
    }

    private func observeWindow(_ window: NSWindow, token: UInt64) {
        guard let state else { return }
        let isWidget = token == state.widgetToken
        if isWidget { window.level = state.pinned ? .floating : .normal }
        if (isWidget ? state.widgetMaximized : state.mainMaximized) && !window.isZoomed { window.zoom(nil) }
        if let old = resizeObservers[token] { NotificationCenter.default.removeObserver(old) }
        resizeObservers[token] = NotificationCenter.default.addObserver(forName: NSWindow.didResizeNotification,
            object: window, queue: .main) { [weak self, weak window] _ in
            guard let self, let window, let state = self.state,
                  !window.isMiniaturized, !window.styleMask.contains(.fullScreen) else { return }
            let zoomed = isWidget ? state.widgetMaximized : state.mainMaximized
            if window.isZoomed != zoomed { self.selectSetting(isWidget ? 4 : 3, value: window.isZoomed ? 1 : 0) }
        }
    }

    private func installContent(_ state: ATMacCalendarState) {
        host.setCustomContent(token: UInt64(state.statusControl), parent: state.mainToken, order: state.statusControl,
            view: AnyView(CalendarTextView(content: content, kind: .status)))
        host.setCustomContent(token: UInt64(state.listControl), parent: state.mainToken, order: state.listControl,
            view: AnyView(CalendarMeetingList(content: content, reportTopRow: { [weak self] in self?.reportTopRow($0) })))
        host.setCustomContent(token: UInt64(state.clockControl), parent: state.widgetToken, order: state.clockControl,
            view: AnyView(CalendarTextView(content: content, kind: .clock)))
        host.setCustomContent(token: UInt64(state.meetingControl), parent: state.widgetToken, order: state.meetingControl,
            view: AnyView(CalendarTextView(content: content, kind: .meeting)))
        for choice in state.choices {
            host.setCustomContent(token: choice.identity, parent: choice.parent, order: choice.control,
                view: AnyView(CalendarChoiceView(content: content, identity: choice.identity,
                    choose: { [weak self] choice, index in self?.choose(choice, index: index) })))
        }
    }

    private func stopClock() {
        clock?.invalidate()
        clock = nil
    }

    private func presentReminder(_ value: ATMacCalendarState) {
        guard let notifications, value.reminderSequence > deliveredReminder,
              !reminderInFlight, Date() >= nextReminderAttempt else { return }
        let sequence = value.reminderSequence
        reminderInFlight = true
        let content = UNMutableNotificationContent()
        content.title = localized("Upcoming meeting", "Ближайшая встреча")
        content.body = value.reminderTitle
        content.sound = .default
        content.userInfo = ["meetingURL": value.reminderURL]
        notifications.requestAuthorization(options: [.alert, .sound]) { [weak self] allowed, _ in
            guard allowed else {
                DispatchQueue.main.async { self?.finishReminder(sequence, accepted: false) }
                return
            }
            DispatchQueue.main.async {
                guard let self, self.state?.reminderSequence == sequence else {
                    self?.reminderInFlight = false
                    return
                }
                notifications.add(UNNotificationRequest(identifier: "calendar-\(sequence)", content: content, trigger: nil)) {
                    error in
                    DispatchQueue.main.async { self.finishReminder(sequence, accepted: error == nil) }
                }
            }
        }
    }

    private func finishReminder(_ sequence: UInt64, accepted: Bool) {
        reminderInFlight = false
        if accepted {
            deliveredReminder = sequence
            application.acknowledge(sequence)
        } else {
            nextReminderAttempt = Date().addingTimeInterval(30)
        }
    }

    public func userNotificationCenter(_ center: UNUserNotificationCenter, willPresent notification: UNNotification,
        withCompletionHandler completionHandler: @escaping (UNNotificationPresentationOptions) -> Void) {
        completionHandler([.banner, .sound])
    }

    public func userNotificationCenter(_ center: UNUserNotificationCenter, didReceive response: UNNotificationResponse,
        withCompletionHandler completionHandler: @escaping () -> Void) {
        let value = response.notification.request.content.userInfo["meetingURL"] as? String
        DispatchQueue.main.async { [weak self] in
            if let value, let url = URL(string: value), url.scheme?.lowercased() == "https", url.host != nil {
                NSWorkspace.shared.open(url)
            } else {
                self?.showCalendar()
            }
            completionHandler()
        }
    }

    public var statusMenuTitle: String { localized("Google Calendar", "Календарь Google") }

    public var statusMenu: some View {
        Group {
            Button(localized("Open calendar", "Открыть календарь"), action: showCalendar)
            Button(state?.widgetVisible == true ? localized("Hide widget", "Скрыть виджет")
                        : localized("Show widget", "Показать виджет")) { self.windowAction(2) }
            Toggle(localized("Keep widget on top", "Виджет поверх всех окон"),
                   isOn: Binding(get: { self.state?.pinned == true }, set: { self.selectSetting(2, value: $0 ? 1 : 0) }))
            Button(localized("Refresh events", "Обновить события")) { self.application.refresh() }
                .disabled(state == nil)
            Divider()
            Button(localized("Quit Calendar", "Выйти из календаря"), action: host.requestStop)
        }
    }
}

private struct CalendarTextView: View {
    enum Kind { case status, clock, meeting }
    @ObservedObject var content: CalendarContent
    let kind: Kind

    var body: some View {
        if let state = content.state {
            switch kind {
            case .status:
                Text(verbatim: state.statusText).frame(maxWidth: .infinity, alignment: .leading)
            case .clock:
                Text(verbatim: state.clockText).font(.system(size: 48, weight: .semibold).monospacedDigit())
                    .lineLimit(1).minimumScaleFactor(0.45).frame(maxWidth: .infinity, alignment: .leading)
            case .meeting:
                Text(verbatim: state.nextMeetingText).font(.title3)
                    .lineLimit(3).frame(maxWidth: .infinity, alignment: .leading)
            }
        }
    }
}

private struct CalendarChoiceView: View {
    @ObservedObject var content: CalendarContent
    let identity: UInt64
    let choose: (ATMacCalendarChoice, Int) -> Void

    var body: some View {
        if let choice = content.state?.choices.first(where: { $0.identity == identity }) {
            Picker(selection: Binding(get: { choice.selected }, set: { choose(choice, $0) })) {
                ForEach(choice.items.indices, id: \.self) { index in Text(verbatim: choice.items[index]).tag(index) }
            } label: { Text(verbatim: choice.title) }
            .pickerStyle(.menu)
        }
    }
}

private struct CalendarRowFrames: PreferenceKey {
    static let defaultValue: [UInt64: CGRect] = [:]
    static func reduce(value: inout [UInt64: CGRect], nextValue: () -> [UInt64: CGRect]) {
        value.merge(nextValue(), uniquingKeysWith: { _, next in next })
    }
}

private struct CalendarMeetingList: View {
    @ObservedObject var content: CalendarContent
    let reportTopRow: (UInt64) -> Void
    @State private var firstRestore = false
    @State private var lastTop: UInt64?

    var body: some View {
        if let state = content.state {
            ScrollViewReader { reader in
                ScrollView {
                    LazyVStack(alignment: .leading, spacing: 0) {
                        ForEach(state.rows, id: \.identity) { row in
                            Text(verbatim: row.title)
                                .frame(maxWidth: .infinity, alignment: .leading)
                                .padding(.horizontal, 8).padding(.vertical, 5)
                                .background(GeometryReader { geometry in
                                    Color.clear.preference(key: CalendarRowFrames.self,
                                        value: [row.identity: geometry.frame(in: .named("calendar-meetings"))])
                                })
                                .id(row.identity)
                            Divider()
                        }
                    }
                }
                .coordinateSpace(name: "calendar-meetings")
                .overlay(Rectangle().strokeBorder(.secondary.opacity(0.45)).allowsHitTesting(false))
                .onAppear { restore(reader, state) }
                .onChange(of: state.rows.first?.identity) { _ in if !firstRestore { restore(reader, state) } }
                .overlayPreferenceValue(CalendarRowFrames.self) { frames in
                    let row = frames.filter({ $0.value.maxY > 1 })
                        .min(by: { $0.value.minY < $1.value.minY })?.key
                    Color.clear.allowsHitTesting(false)
                        .onAppear { record(row) }
                        .onChange(of: row) { record($0) }
                }
            }
        }
    }

    private func record(_ row: UInt64?) {
        guard let row else { return }
        DispatchQueue.main.async {
            guard firstRestore, lastTop != row else { return }
            lastTop = row
            reportTopRow(row)
        }
    }

    private func restore(_ reader: ScrollViewProxy, _ state: ATMacCalendarState) {
        guard !state.rows.isEmpty else { return }
        let index = min(max(0, state.topRow), state.rows.count - 1)
        let identity = state.rows[index].identity
        lastTop = identity
        DispatchQueue.main.async {
            reader.scrollTo(identity, anchor: .top)
            firstRestore = true
        }
    }
}
