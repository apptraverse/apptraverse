import Foundation

struct CalendarReminderRequest {
    // The model sequence starts over when a new session opens.
    private let session = UUID()

    func identifier(sequence: UInt64) -> String {
        "calendar-\(session.uuidString)-\(sequence)"
    }

    func currentURL(for identifier: String, sequence: UInt64, urlText: String) -> URL? {
        guard sequence != 0, identifier == self.identifier(sequence: sequence),
              let url = URL(string: urlText), url.scheme?.lowercased() == "https",
              let host = url.host, !host.isEmpty else { return nil }
        return url
    }
}
