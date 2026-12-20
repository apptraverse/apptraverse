import AppKit
import SwiftUI
import AppTraverseMacUI
import AppTraverseCalendarMac

final class CalendarLifecycle: NSObject, NSApplicationDelegate {
    weak var desktop: CalendarMacDesktop?
    private var waitingForSave = false

    func applicationShouldTerminate(_ sender: NSApplication) -> NSApplication.TerminateReply {
        guard let desktop else { return .terminateNow }
        waitingForSave = true
        desktop.host.requestStop()
        return .terminateLater
    }

    func finished(_ status: Int32) {
        if waitingForSave {
            waitingForSave = false
            NSApplication.shared.reply(toApplicationShouldTerminate: status == 0)
            if status != 0 { exit(status) }
        } else {
            exit(status)
        }
    }
}

@main
struct CalendarMacMain: App {
    @NSApplicationDelegateAdaptor(CalendarLifecycle.self) private var lifecycle
    @StateObject private var desktop: CalendarMacDesktop

    init() {
        let instance = CalendarMacDesktop(enablesNotifications: true)
        _desktop = StateObject(wrappedValue: instance)
        lifecycle.desktop = instance
        instance.host.sessionDidFinish = { [weak lifecycle] status in lifecycle?.finished(status) }
    }

    var body: some Scene {
        MacApplicationScenes(host: desktop.host, quitTitle: desktop.quitTitle)
        MenuBarExtra(desktop.statusMenuTitle, systemImage: "calendar") { desktop.statusMenu }
    }
}
