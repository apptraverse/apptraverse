import AppKit
import Combine
import Foundation
import SwiftUI
import UserNotifications
import AppTraverseMacUI
@_exported import AppTraverseCalendarMacBridge

private final class CalendarContent: ObservableObject {
    struct ListGeneration: Equatable {
        let firstRow: UInt64
        let anchorRevision: UInt64
    }

    @Published private(set) var state: ATMacCalendarState?
    private var anchorRevision: UInt64 = 0

    var listGeneration: ListGeneration? {
        guard let first = state?.rows.first else { return nil }
        return ListGeneration(firstRow: first.identity, anchorRevision: anchorRevision)
    }

    func apply(_ value: ATMacCalendarState) {
        // A provider refresh can move the same meeting while leaving the row controls in place.
        if let previous = state, !value.topMeeting.isEmpty, previous.topMeeting == value.topMeeting,
           previous.topRow != value.topRow, previous.rows.first?.identity == value.rows.first?.identity {
            anchorRevision += 1
        }
        state = value
    }
}

public final class CalendarMacDesktop: NSObject, ObservableObject, UNUserNotificationCenterDelegate {
    public let objectWillChange = ObservableObjectPublisher()
    private let content = CalendarContent()
    public var state: ATMacCalendarState? { content.state }
    private var nativeHost: MacApplicationHost!
    public var host: MacApplicationHost { nativeHost }
    private var application: ATMacCalendarApplication!
    private var clock: Timer?
    private var appearanceObserver: NSKeyValueObservation?
    private var activationObserver: NSObjectProtocol?
    private var windowObservers: [UInt64: [NSObjectProtocol]] = [:]
    private var stopping = false
    private var activateMain = false
    private var reminderInFlight = false
    private var deliveredReminder: UInt64 = 0
    private var nextReminderAttempt = Date.distantPast
    private let reminderRequest = CalendarReminderRequest()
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
        host.willStopSession = { [weak self] in self?.stop() }
        activationObserver = NotificationCenter.default.addObserver(
            forName: NSApplication.didBecomeActiveNotification, object: nil, queue: .main
        ) { [weak self] _ in self?.updateApplicationQuitTitle() }
        notifications?.delegate = self
    }

    deinit {
        clock?.invalidate()
        if let activationObserver { NotificationCenter.default.removeObserver(activationObserver) }
        for observers in windowObservers.values {
            observers.forEach(NotificationCenter.default.removeObserver)
        }
    }

    public func selectSetting(_ setting: Int, value: Int) { application.selectSetting(setting, value: value) }
    public func windowAction(_ action: Int) { application.windowAction(action) }
    fileprivate func choose(_ choice: ATMacCalendarChoice, index: Int) { application.choose(choice.identity, item: index) }
    fileprivate func reportTopRow(_ row: UInt64) { application.setTopRow(row) }

    public func showCalendar() {
        guard let state, !stopping else { return }
        if state.mainVisible {
            host.setWindowVisible(true, token: state.mainToken, activate: true)
        } else {
            activateMain = true
            windowAction(0)
        }
    }

    var russian: Bool { state?.language == 1 }
    func localized(_ english: String, _ russian: String) -> String { self.russian ? russian : english }

    private func apply(_ value: ATMacCalendarState) {
        guard !stopping else { return }
        let previous = state
        objectWillChange.send()
        content.apply(value)
        if previous?.language != value.language { updateApplicationQuitTitle() }
        if previous == nil {
            installContent(value)
            appearanceObserver = NSApplication.shared.observe(\.effectiveAppearance, options: [.new]) {
                [weak self] _, _ in
                DispatchQueue.main.async {
                    guard let self, !self.stopping else { return }
                    self.application.observeSystemAppearance()
                }
            }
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
        guard !stopping, let state else { return }
        let isWidget = token == state.widgetToken
        if isWidget { window.level = state.pinned ? .floating : .normal }
        else { updateApplicationQuitTitle() }
        if (isWidget ? state.widgetMaximized : state.mainMaximized) && !window.isZoomed { window.zoom(nil) }
        removeWindowObservers(token)
        let center = NotificationCenter.default
        let resize = center.addObserver(forName: NSWindow.didResizeNotification,
            object: window, queue: .main) { [weak self, weak window] _ in
            guard let self, !self.stopping, let window, let state = self.state,
                  !window.isMiniaturized, !window.styleMask.contains(.fullScreen) else { return }
            let zoomed = isWidget ? state.widgetMaximized : state.mainMaximized
            if window.isZoomed != zoomed { self.selectSetting(isWidget ? 4 : 3, value: window.isZoomed ? 1 : 0) }
        }
        let close = center.addObserver(forName: NSWindow.willCloseNotification,
            object: window, queue: .main) { [weak self] _ in self?.removeWindowObservers(token) }
        windowObservers[token] = [resize, close]
    }

    private func removeWindowObservers(_ token: UInt64) {
        windowObservers.removeValue(forKey: token)?.forEach(NotificationCenter.default.removeObserver)
    }

    private func installContent(_ state: ATMacCalendarState) {
        precondition(state.statusControl != 0 && state.listControl != 0 && state.clockControl != 0 &&
                     state.meetingControl != 0 && state.choices.count == 4,
                     "Calendar graph is missing a required presentation control")
        host.setCustomContent(token: UInt64(state.statusControl), parent: state.mainToken, order: state.statusControl,
            view: AnyView(CalendarTextView(content: content, kind: .status)))
        host.setCustomContent(token: UInt64(state.listControl), parent: state.mainToken, order: state.listControl,
            view: AnyView(CalendarMeetingList(content: content, reportTopRow: { [weak self] in self?.reportTopRow($0) })))
        host.setWindowContentFit(maximumWidth: 420, token: state.widgetToken)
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

    private func stop() {
        stopping = true
        clock?.invalidate()
        clock = nil
        appearanceObserver?.invalidate()
        appearanceObserver = nil
        for token in Array(windowObservers.keys) { removeWindowObservers(token) }
        notifications?.delegate = nil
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
        notifications.requestAuthorization(options: [.alert, .sound]) { [weak self] allowed, error in
            if let error = error as NSError? {
                NSLog("Calendar notification authorization failed (%@ %ld)", error.domain, error.code)
            }
            guard allowed else {
                DispatchQueue.main.async { self?.finishReminder(sequence, accepted: false) }
                return
            }
            DispatchQueue.main.async {
                guard let self, !self.stopping, self.state?.reminderSequence == sequence else {
                    self?.reminderInFlight = false
                    return
                }
                let identifier = self.reminderRequest.identifier(sequence: sequence)
                notifications.add(UNNotificationRequest(identifier: identifier, content: content, trigger: nil)) {
                    [weak self] error in
                    if let error = error as NSError? {
                        NSLog("Calendar notification request failed (%@ %ld)", error.domain, error.code)
                    }
                    DispatchQueue.main.async { self?.finishReminder(sequence, accepted: error == nil) }
                }
            }
        }
    }

    private func finishReminder(_ sequence: UInt64, accepted: Bool) {
        guard !stopping else { return }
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
        let identifier = response.notification.request.identifier
        let isDefaultAction = response.actionIdentifier == UNNotificationDefaultActionIdentifier
        DispatchQueue.main.async { [weak self] in
            defer { completionHandler() }
            guard isDefaultAction, let self, let state = self.state, !self.stopping else { return }
            if let url = self.reminderRequest.currentURL(for: identifier, sequence: state.reminderSequence,
                                                         urlText: state.reminderURL) {
                NSWorkspace.shared.open(url)
            } else {
                self.showCalendar()
            }
        }
    }

    public var statusMenuTitle: String { localized("Google Calendar", "Календарь Google") }
    private var quitTitle: String { localized("Quit Calendar", "Выйти из календаря") }

    private func updateApplicationQuitTitle() {
        // Update the native label after SwiftUI mounts the standard command, preserving its action.
        DispatchQueue.main.async { [weak self] in
            guard let self, !self.stopping,
                  let applicationMenu = NSApplication.shared.mainMenu?.items.first?.submenu,
                  let quit = applicationMenu.items.first(where: {
                      $0.keyEquivalent == "q" &&
                          $0.keyEquivalentModifierMask.intersection(.deviceIndependentFlagsMask) == .command
                  }) else { return }
            let title = self.quitTitle
            if quit.title != title { quit.title = title }
        }
    }

    public var statusMenu: some View {
        Group {
            Button(localized("Open calendar", "Открыть календарь"), action: showCalendar)
                .disabled(state == nil || stopping)
            Button(state?.widgetVisible == true ? localized("Hide widget", "Скрыть виджет")
                        : localized("Show widget", "Показать виджет")) { self.windowAction(2) }
                .disabled(state == nil || stopping)
            Toggle(localized("Keep widget on top", "Виджет поверх всех окон"),
                   isOn: Binding(get: { self.state?.pinned == true }, set: { self.selectSetting(2, value: $0 ? 1 : 0) }))
                .disabled(state == nil || stopping)
            Button(localized("Refresh events", "Обновить события")) { self.application.refresh() }
                .disabled(state?.refreshEnabled != true || stopping)
            Divider()
            Button(quitTitle, action: host.requestStop)
        }
    }
}

private struct CalendarTextView: View {
    enum Kind { case status, clock, meeting }
    @ObservedObject var content: CalendarContent
    @ScaledMetric(relativeTo: .largeTitle) private var clockSize = 48.0
    let kind: Kind

    var body: some View {
        if let state = content.state {
            switch kind {
            case .status:
                Text(verbatim: state.statusText).frame(maxWidth: .infinity, alignment: .leading)
            case .clock:
                Text(verbatim: state.clockText).font(.system(size: clockSize, weight: .semibold).monospacedDigit())
                    .lineLimit(1).minimumScaleFactor(0.45).frame(maxWidth: .infinity, alignment: .leading)
            case .meeting:
                Text(verbatim: state.nextMeetingText).font(.title3)
                    .fixedSize(horizontal: false, vertical: true)
                    .frame(maxWidth: .infinity, alignment: .leading)
            }
        }
    }
}

private struct CalendarChoiceView: View {
    @ObservedObject var content: CalendarContent
    let identity: UInt64
    let choose: (ATMacCalendarChoice, Int) -> Void

    var body: some View {
        let choice = content.state!.choices.first { $0.identity == identity }!
        Picker(selection: Binding(get: { choice.selected }, set: { choose(choice, $0) })) {
            ForEach(choice.items.indices, id: \.self) { index in Text(verbatim: choice.items[index]).tag(index) }
        } label: { Text(verbatim: choice.title) }
        .pickerStyle(.menu)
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
    @Environment(\.colorSchemeContrast) private var contrast
    @State private var restoredRows: CalendarContent.ListGeneration?
    @State private var lastTop: UInt64?

    var body: some View {
        if let state = content.state {
            let generation = content.listGeneration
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
                // The graph supplies the list's minimum height and allocates the viewport.
                // Measuring the unbounded scroll content would expand the outer window viewport.
                .frame(minHeight: 0, idealHeight: 0, maxHeight: .infinity)
                .coordinateSpace(name: "calendar-meetings")
                .overlay(Rectangle().strokeBorder(
                    contrast == .increased ? Color.primary : Color.secondary.opacity(0.45))
                    .allowsHitTesting(false))
                .onAppear { restore(reader, generation: generation) }
                .onChange(of: generation) { restore(reader, generation: $0) }
                .overlayPreferenceValue(CalendarRowFrames.self) { frames in
                    let row = frames.filter({ $0.value.maxY > 1 })
                        .min(by: { $0.value.minY < $1.value.minY })?.key
                    Color.clear.allowsHitTesting(false)
                        .onAppear { record(row, generation: generation) }
                        .onChange(of: row) { record($0, generation: generation) }
                }
            }
        }
    }

    private func record(_ row: UInt64?, generation: CalendarContent.ListGeneration?) {
        guard let row, let generation, restoredRows == generation else { return }
        DispatchQueue.main.async {
            guard restoredRows == generation, content.listGeneration == generation,
                  lastTop != row else { return }
            lastTop = row
            reportTopRow(row)
        }
    }

    private func restore(_ reader: ScrollViewProxy, generation: CalendarContent.ListGeneration?) {
        restoredRows = nil
        lastTop = nil
        guard let generation else { return }
        DispatchQueue.main.async {
            guard let state = content.state, content.listGeneration == generation else { return }
            let index = min(max(0, state.topRow), state.rows.count - 1)
            let identity = state.rows[index].identity
            lastTop = identity
            reader.scrollTo(identity, anchor: .top)
            restoredRows = generation
        }
    }
}
