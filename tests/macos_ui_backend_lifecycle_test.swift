import Foundation
import SwiftUI
@testable import AppTraverseMacUI

private final class CommandSink: MacUiCommandSink {
    var buttonClicks: [UInt64] = []
    var selections: [Int] = []
    var activations: [Int] = []
    var scrolls: [MacListScrollAnchor] = []
    var scrollTokens: [UInt64] = []

    func clickButton(_ token: UInt64) { buttonClicks.append(token) }
    func selectListRow(_ row: Int, token: UInt64) { selections.append(row) }
    func activateListRow(_ row: Int, token: UInt64) { activations.append(row) }
    func reportListScrollRowIdentity(_ rowIdentity: UInt64, offsetDip: Int32, token: UInt64) {
        scrolls.append(MacListScrollAnchor(rowIdentity: rowIdentity, offsetDip: offsetDip))
        scrollTokens.append(token)
    }
}

@main
private enum MacUiBackendLifecycleTest {
    static func main() {
        let sink = CommandSink()
        let button = MacButtonAdapter(token: 11, commandSink: sink)
        button.click()
        precondition(sink.buttonClicks.isEmpty)
        button.enabled = true
        button.click()
        button.disconnect()
        button.click()
        precondition(sink.buttonClicks == [11])

        let list = MacListAdapter(token: 12, commandSink: sink)
        let binding = list.selection
        let first = MacListRowSnapshot(id: 1001, text: "Same label")
        let second = MacListRowSnapshot(id: 1002, text: "Same label")
        list.sync(rows: [first, second], selectedRow: 1)
        precondition(binding.wrappedValue == second.id)
        list.sync(rows: [second], selectedRow: 0)
        binding.wrappedValue = first.id
        list.activate(first.id)
        precondition(sink.selections.isEmpty && sink.activations.isEmpty)
        binding.wrappedValue = second.id
        list.activate(second.id)
        list.disconnect()
        binding.wrappedValue = second.id
        precondition(sink.selections == [0] && sink.activations == [0])

        let scrolling = MacListAdapter(token: 13, commandSink: sink)
        let saved = MacListScrollAnchor(rowIdentity: second.id, offsetDip: 13)
        let observed = MacListScrollAnchor(rowIdentity: second.id, offsetDip: 27)
        scrolling.sync(rows: [first, second], selectedRow: nil, scrollAnchor: saved)
        precondition(scrolling.scrollAnchor == saved && sink.scrolls.isEmpty)

        scrolling.sync(rows: [first], selectedRow: nil, scrollAnchor: saved)
        precondition(scrolling.scrollAnchor == saved)
        scrolling.reportScroll(observed)
        precondition(sink.scrolls.isEmpty)

        scrolling.sync(rows: [second, first], selectedRow: nil, scrollAnchor: saved)
        precondition(scrolling.scrollAnchor == saved && sink.scrolls.isEmpty)
        scrolling.reportScroll(observed)
        scrolling.reportScroll(MacListScrollAnchor(rowIdentity: second.id, offsetDip: -1))
        scrolling.disconnect()
        scrolling.reportScroll(MacListScrollAnchor(rowIdentity: second.id, offsetDip: 31))
        precondition(sink.scrolls == [observed] && sink.scrollTokens == [13])
    }
}
