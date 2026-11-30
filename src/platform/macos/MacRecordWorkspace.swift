import Foundation
import SwiftUI

/// A presentation command. The caller supplies the localized label, the stable
/// identifier, and the intent that reaches its model.
public struct MacCommand: Identifiable {
    public let id: String
    public let title: String
    public let symbol: String?
    public let enabled: Bool
    public let role: ButtonRole?
    public let shortcut: KeyboardShortcut?
    public let action: () -> Void

    public init(id: String, title: String, symbol: String? = nil,
                enabled: Bool = true, role: ButtonRole? = nil,
                shortcut: KeyboardShortcut? = nil, action: @escaping () -> Void) {
        self.id = id
        self.title = title
        self.symbol = symbol
        self.enabled = enabled
        self.role = role
        self.shortcut = shortcut
        self.action = action
    }
}

private struct MacCommandButton: View {
    let command: MacCommand

    var body: some View {
        Button(role: command.role, action: command.action) {
            if let symbol = command.symbol {
                Label {
                    Text(verbatim: command.title)
                } icon: {
                    Image(systemName: symbol)
                }
            } else {
                Text(verbatim: command.title)
            }
        }
        .disabled(!command.enabled)
        .keyboardShortcut(command.shortcut)
        .accessibilityIdentifier(command.id)
        .help(command.title)
    }
}

public struct MacCommandBar: View {
    private let commands: [MacCommand]

    public init(_ commands: [MacCommand]) {
        self.commands = commands
    }

    public var body: some View {
        ScrollView(.horizontal, showsIndicators: false) {
            HStack(spacing: 6) {
                ForEach(commands) { command in
                    MacCommandButton(command: command)
                }
            }
            .padding(.vertical, 1)
        }
    }
}

/// A native record table row. The identifier belongs to the model and must
/// remain stable when the labels or the visible row order change.
public struct MacTableRow: Identifiable, Equatable {
    public let id: String
    public let cells: [String]
    public let symbol: String?

    public init(id: String, cells: [String], symbol: String? = nil) {
        self.id = id
        self.cells = cells
        self.symbol = symbol
    }

    fileprivate func cell(_ column: Int) -> String {
        cells.indices.contains(column) ? cells[column] : ""
    }
}

public struct MacTableSort: Equatable {
    public let column: Int
    public let ascending: Bool

    public init(column: Int, ascending: Bool) {
        self.column = column
        self.ascending = ascending
    }
}

private struct MacRecordComparator: SortComparator {
    let column: Int
    var order: SortOrder = .forward

    func compare(_ lhs: MacTableRow, _ rhs: MacTableRow) -> ComparisonResult {
        if order == .forward {
            lhs.cell(column).localizedStandardCompare(rhs.cell(column))
        } else {
            rhs.cell(column).localizedStandardCompare(lhs.cell(column))
        }
    }
}

private struct MacRecordCell: View {
    let row: MacTableRow
    let column: Int
    let tableIdentifier: String

    var body: some View {
        HStack(spacing: 6) {
            if column == 0, let symbol = row.symbol {
                Image(systemName: symbol)
                    .foregroundStyle(.secondary)
                    .accessibilityHidden(true)
            }
            Text(verbatim: row.cell(column))
                .lineLimit(1)
                .accessibilityIdentifier("\(tableIdentifier).row.\(row.id).column.\(column)")
        }
        .help(row.cell(column))
    }
}

/// A native selectable table for browser panes, operation queues, and journals.
/// The rows, selection, and optional sort order come from the caller. The table
/// reports user edits through the bindings and never reorders its rows itself.
/// One to four columns are supported, with native header sorting in the
/// four-column layout.
public struct MacRecordTable: View {
    private let rows: [MacTableRow]
    private let columns: [String]
    private let accessibilityName: String
    private let identifier: String
    private let openTitle: String?
    private let onOpen: ((String) -> Void)?
    private let sort: Binding<MacTableSort>?
    private let contextCommands: (Set<String>) -> [MacCommand]
    @Binding private var selection: Set<String>

    public init(rows: [MacTableRow], columns: [String], selection: Binding<Set<String>>,
                accessibilityName: String, identifier: String, openTitle: String? = nil,
                onOpen: ((String) -> Void)? = nil, sort: Binding<MacTableSort>? = nil,
                contextCommands: @escaping (Set<String>) -> [MacCommand] = { _ in [] }) {
        precondition((1...4).contains(columns.count))
        precondition(sort == nil || columns.count == 4)
        self.rows = rows
        self.columns = columns
        self._selection = selection
        self.accessibilityName = accessibilityName
        self.identifier = identifier
        self.openTitle = openTitle
        self.onOpen = onOpen
        self.sort = sort
        self.contextCommands = contextCommands
    }

    private var comparator: Binding<[MacRecordComparator]> {
        Binding {
            guard let value = sort?.wrappedValue, columns.indices.contains(value.column) else { return [] }
            return [MacRecordComparator(column: value.column, order: value.ascending ? .forward : .reverse)]
        } set: { proposed in
            guard let value = proposed.first else { return }
            sort?.wrappedValue = MacTableSort(column: value.column, ascending: value.order == .forward)
        }
    }

    private func column(_ index: Int) -> TableColumn<MacTableRow, Never, MacRecordCell, Text> {
        TableColumn(columns[index]) {
            MacRecordCell(row: $0, column: index, tableIdentifier: identifier)
        }
    }

    private func sortable(_ index: Int) -> TableColumn<MacTableRow, MacRecordComparator, MacRecordCell, Text> {
        TableColumn(columns[index], sortUsing: MacRecordComparator(column: index)) {
            MacRecordCell(row: $0, column: index, tableIdentifier: identifier)
        }
    }

    @ViewBuilder private var table: some View {
        if sort != nil {
            Table(rows, selection: $selection, sortOrder: comparator) {
                sortable(0)
                sortable(1)
                sortable(2)
                sortable(3)
            }
        } else {
            switch columns.count {
            case 1:
                Table(rows, selection: $selection) { column(0) }
            case 2:
                Table(rows, selection: $selection) { column(0); column(1) }
            case 3:
                Table(rows, selection: $selection) { column(0); column(1); column(2) }
            default:
                Table(rows, selection: $selection) { column(0); column(1); column(2); column(3) }
            }
        }
    }

    private func open(_ ids: Set<String>) {
        guard ids.count == 1, let id = ids.first else { return }
        onOpen?(id)
    }

    private var primaryAction: ((Set<String>) -> Void)? {
        onOpen == nil ? nil : open
    }

    public var body: some View {
        table
            .contextMenu(forSelectionType: String.self, menu: { ids in
                if let openTitle, onOpen != nil, ids.count == 1 {
                    Button { open(ids) } label: { Text(verbatim: openTitle) }
                }
                ForEach(contextCommands(ids)) { command in
                    MacCommandButton(command: command)
                }
            }, primaryAction: primaryAction)
            .accessibilityLabel(Text(verbatim: accessibilityName))
            .accessibilityIdentifier(identifier)
    }
}

/// Address navigation, commands, content, and status for a browser pane.
/// The binding represents the caller's editing buffer. Enter submits it.
public struct MacBrowserPane<Content: View>: View {
    private let title: String
    private let pathLabel: String
    private let status: String
    private let controls: [MacCommand]
    private let identifier: String
    private let onNavigate: () -> Void
    private let content: Content
    @Binding private var path: String

    public init(title: String, path: Binding<String>, pathLabel: String, status: String,
                controls: [MacCommand], identifier: String, onNavigate: @escaping () -> Void,
                @ViewBuilder content: () -> Content) {
        self.title = title
        self._path = path
        self.pathLabel = pathLabel
        self.status = status
        self.controls = controls
        self.identifier = identifier
        self.onNavigate = onNavigate
        self.content = content()
    }

    public var body: some View {
        VStack(alignment: .leading, spacing: 0) {
            VStack(alignment: .leading, spacing: 6) {
                Text(verbatim: title)
                    .font(.headline)
                    .accessibilityAddTraits(.isHeader)
                TextField(pathLabel, text: $path)
                    .textFieldStyle(.roundedBorder)
                    .onSubmit(onNavigate)
                    .accessibilityIdentifier(identifier + ".path")
                if !controls.isEmpty {
                    MacCommandBar(controls)
                }
            }
            .padding(8)
            Divider()
            content
                .frame(maxWidth: .infinity, maxHeight: .infinity)
            if !status.isEmpty {
                Divider()
                Text(verbatim: status)
                    .font(.callout)
                    .foregroundStyle(.secondary)
                    .textSelection(.enabled)
                    .padding(.horizontal, 8)
                    .padding(.vertical, 6)
                    .accessibilityIdentifier(identifier + ".status")
            }
        }
        .accessibilityElement(children: .contain)
        .accessibilityIdentifier(identifier)
    }
}

/// Native splitters keep the two primary panes and a lower accessory usable
/// with pointer and system accessibility navigation.
public struct MacSplitWorkspace<Left: View, Right: View, Bottom: View>: View {
    private let left: Left
    private let right: Right
    private let bottom: Bottom

    public init(@ViewBuilder left: () -> Left, @ViewBuilder right: () -> Right,
                @ViewBuilder bottom: () -> Bottom) {
        self.left = left()
        self.right = right()
        self.bottom = bottom()
    }

    public var body: some View {
        VSplitView {
            HSplitView {
                left.frame(minWidth: 220, idealWidth: 430, maxWidth: .infinity)
                right.frame(minWidth: 220, idealWidth: 430, maxWidth: .infinity)
            }
            .frame(minHeight: 190, idealHeight: 410, maxHeight: .infinity)
            bottom.frame(minHeight: 86, idealHeight: 126)
        }
    }
}
