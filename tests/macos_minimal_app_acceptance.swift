import Foundation
import SwiftUI
@testable import AppTraverseMacUI

@main
private struct MacMinimalAppAcceptance: App {
    @StateObject private var host: MacApplicationHost

    init() {
        ATRegisterMinimalMacApplication()
        let arguments = CommandLine.arguments
        func value(_ flag: String) -> String? {
            guard let index = arguments.firstIndex(of: flag), arguments.indices.contains(index + 1) else { return nil }
            return arguments[index + 1]
        }
        let profile = value("--state-dir")
        let row = value("--row")
        let width = value("--width").flatMap(Int.init).map { CGFloat($0) }
        let cold = arguments.contains("--cold")
        precondition(!cold || (row != nil && width != nil))
        let directory = profile.map { URL(fileURLWithPath: $0, isDirectory: true) }
            ?? FileManager.default.temporaryDirectory
            .appendingPathComponent("apptraverse-minimal-\(UUID())", isDirectory: true)
        let host = MacApplicationHost { ATCreateMinimalApplicationBridge(directory.path, $0) }
        _host = StateObject(wrappedValue: host)
        host.onFinished = { [weak host] status in
            precondition(status == 0 && host?.windows.isEmpty == true)
            let files = FileManager.default.enumerator(at: directory, includingPropertiesForKeys: nil)
            let saved = (files?.allObjects as? [URL] ?? []).filter { $0.lastPathComponent == "user.bin" }
            precondition(saved.count == 2 && saved.allSatisfy { !(try! Data(contentsOf: $0)).isEmpty })
            if profile == nil { try! FileManager.default.removeItem(at: directory) }
            print("PASS: MinimalApp SwiftUI primary close saves USER and LOCAL and tears down")
            exit(status)
        }
        Task { @MainActor in
            func wait(_ step: String, until ready: () -> Bool) async {
                let deadline = Date().addingTimeInterval(30)
                while !ready() {
                    if Date() >= deadline {
                        fputs("MinimalApp timed out: \(step)\n", stderr)
                        exit(1)
                    }
                    try! await Task.sleep(nanoseconds: 25_000_000)
                }
                print("PASS: \(step)")
                fflush(stdout)
            }
            await wait("MinimalApp mounts its primary SwiftUI scene") {
                host.window(for: host.primarySceneID)?.clientSize != nil &&
                    host.nativeWindows[host.primarySceneID] != nil
            }
            let main = host.window(for: host.primarySceneID)!
            let mainWindow = host.nativeWindows[main.sceneID]!
            precondition(main.buttons.map(\.controlID).sorted() == [7101, 7103])
            precondition(main.lists.map(\.controlID) == [7102])
            if cold {
                await wait("cold MinimalApp restores its USER title and LOCAL width") {
                    main.title == "Activated Row \(row!)" && main.clientSize?.width == width
                }
                host.nativeWindows.performClose(host.primarySceneID)
                return
            }
            main.buttons.first { $0.title == "Open Detail" }!.click()
            var detail: MacWindowAdapter? {
                host.windows.values.first { $0.title == "Detail Panel" }
            }
            await wait("MinimalApp mounts the Detail Panel scene") {
                guard let detail else { return false }
                return detail.clientSize != nil && host.nativeWindows[detail.sceneID] != nil
            }
            let detailID = detail!.sceneID
            precondition(detail!.buttons.map(\.controlID).sorted() == [7201, 7203])
            precondition(detail!.lists.map(\.controlID) == [7202])
            detail!.buttons.first { $0.title == "Close Detail" }!.click()
            await wait("MinimalApp removes a model-closed detail scene") {
                detail == nil && host.nativeWindows[detailID] == nil
            }
            precondition(host.window(for: host.primarySceneID) === main)
            if let row, let width {
                let list = main.lists[0]
                list.activate(list.rows.first { $0.text == "Row \(row)" }!.id)
                await wait("MinimalApp stores the activated row title") { main.title == "Activated Row \(row)" }
                mainWindow.setContentSize(CGSize(width: width, height: 410))
                await wait("MinimalApp measures its resized native window") { main.clientSize?.width == width }
                host.nativeWindowChanged(main.sceneID, mainWindow, commit: true)
            }
            host.nativeWindows.performClose(host.primarySceneID)
        }
    }

    var body: some Scene { MacApplicationScenes(host: host) }
}
