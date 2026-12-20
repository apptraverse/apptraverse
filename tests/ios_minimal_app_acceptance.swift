import Foundation
import SwiftUI
import UIKit
@testable import AppTraverseIosUI

private final class MinimalScenario {
    let host: IosApplicationHost
    let directory: URL
    private var started = false

    init(directory: URL) {
        self.directory = directory
        try! FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
        host = IosApplicationHost { ATCreateMinimalApplicationBridge(directory.path, $0) }
    }

    private func button(_ title: String) -> IosButtonAdapter {
        host.activeScene!.buttons.first { $0.title == title }!
    }

    @MainActor private func capture(_ name: String) {
        let window = UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }
            .flatMap(\.windows).first { $0.isKeyWindow }!
        let image = UIGraphicsImageRenderer(bounds: window.bounds).image { _ in
            _ = window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
        }
        try! image.pngData()!.write(to: directory.appendingPathComponent(name + ".png"))
    }

    @MainActor private func wait(_ name: String, until ready: () -> Bool) async {
        let deadline = Date().addingTimeInterval(30)
        while !ready() {
            precondition(Date() < deadline, "MinimalApp timed out: \(name)")
            try! await Task.sleep(nanoseconds: 30_000_000)
        }
        print("PASS: " + name)
        fflush(stdout)
    }

    @MainActor func run(cold: Bool) async {
        guard !started else { return }
        started = true
        if cold {
            await wait("cold MinimalApp restores the applied title and the disabled button") {
                guard let main = self.host.activeScene, main.title == "Applied" else { return false }
                return main.buttons.first { $0.controlID == 7101 }?.enabled == false &&
                    main.lists.map(\.controlID) == [7102] && self.host.latestViewport.width > 0
            }
            capture("cold-main")
            await finish("result-cold.txt")
            return
        }
        await wait("MinimalApp SwiftUI main layout mounts") {
            self.host.activeScene?.title == "Minimal App" &&
                self.host.activeScene?.snapshot?.buttons.count == 2 &&
                self.host.activeScene?.lists.first?.rows.count == 2 &&
                self.host.latestViewport.width > 0
        }
        let main = host.activeScene!
        precondition(main.buttons.map(\.controlID).sorted() == [7101, 7103])
        precondition(main.lists.map(\.controlID) == [7102])
        capture("main")
        let list = main.lists[0]
        let row = list.rows[1].id
        list.select(row)
        await wait("MinimalApp list uses model selection") { list.selectedIdentity == row }
        list.activate(row)
        await wait("MinimalApp row activation updates the title") { main.title == "Activated Row B" }
        button("Apply").click()
        await wait("MinimalApp Apply updates the title, list and enabled state") {
            main.title == "Applied" && !self.button("Apply").enabled && list.selectedIdentity == nil
        }
        button("Open Detail").click()
        await wait("MinimalApp Detail mounts through the shared SwiftUI host") {
            self.host.activeScene?.title == "Detail Panel" &&
                self.host.activeScene?.snapshot?.buttons.count == 2 &&
                self.host.activeScene?.lists.first?.rows.count == 2
        }
        let detail = host.activeScene!
        precondition(detail !== main && host.pageTokens.count == 1)
        precondition(detail.buttons.map(\.controlID).sorted() == [7201, 7203])
        precondition(detail.lists.map(\.controlID) == [7202])
        capture("detail")
        button("Close Detail").click()
        await wait("MinimalApp Close releases Detail and restores the same main state") {
            self.host.activeScene === main && self.host.scenes[detail.id] == nil &&
                main.title == "Applied" && !self.button("Apply").enabled
        }
        host.requestBackgroundCheckpoint()
        await wait("MinimalApp saves separate USER and LOCAL on the continuing session") {
            self.host.lastBackgroundSaveExitCode() == 0 && self.host.activeScene === main
        }
        await finish("result.txt")
    }

    @MainActor private func finish(_ result: String) async {
        let files = (FileManager.default.enumerator(at: directory, includingPropertiesForKeys: nil)?
            .allObjects as? [URL] ?? []).filter { $0.lastPathComponent == "user.bin" }
        precondition(files.count == 2 && files.contains {
            $0.deletingLastPathComponent().lastPathComponent == "local"
        })
        precondition(files.allSatisfy { !(try! Data(contentsOf: $0)).isEmpty })
        host.requestStop()
        await wait("MinimalApp stops and releases all presenters") {
            self.host.lastModelExitCode() == 0 && self.host.scenes.isEmpty &&
                self.host.buttons.isEmpty && self.host.lists.isEmpty
        }
        try! Data("PASS".utf8).write(to: directory.appendingPathComponent(result))
        exit(0)
    }
}

@main
private struct MinimalIosAcceptance: App {
    @StateObject private var host: IosApplicationHost
    private let scenario: MinimalScenario
    private let cold: Bool

    init() {
        ATRegisterMinimalIosApplication()
        let arguments = CommandLine.arguments
        cold = arguments.contains("--cold")
        let run = arguments[arguments.firstIndex(of: "--run-id")! + 1]
        let directory = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
            .appendingPathComponent("MinimalAppAcceptance")
            .appendingPathComponent(run)
        let scenario = MinimalScenario(directory: directory)
        self.scenario = scenario
        _host = StateObject(wrappedValue: scenario.host)
    }

    var body: some Scene {
        WindowGroup {
            IosApplicationRootView(host: host).task { await scenario.run(cold: cold) }
        }
    }
}
