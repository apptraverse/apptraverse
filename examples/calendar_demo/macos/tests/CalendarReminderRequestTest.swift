import Foundation

@main
struct CalendarReminderRequestTest {
    static func main() {
        let request = CalendarReminderRequest()
        let delivered = request.identifier(sequence: 7)
        let original = "https://meet.example/original"
        let survivor = "https://meet.example/survivor"

        precondition(request.currentURL(for: delivered, sequence: 7, urlText: original)?.absoluteString == original)
        precondition(request.currentURL(for: delivered, sequence: 7, urlText: survivor)?.absoluteString == survivor)
        print("PASS: the delivered reminder opens the current link for its group after cancellation")

        precondition(request.currentURL(for: delivered, sequence: 8, urlText: survivor) == nil)
        precondition(request.currentURL(for: delivered, sequence: 0, urlText: survivor) == nil)
        precondition(CalendarReminderRequest().currentURL(for: delivered, sequence: 7, urlText: survivor) == nil)
        precondition(request.currentURL(for: "calendar-7", sequence: 7, urlText: survivor) == nil)
        print("PASS: stale, cleared, previous-session and legacy notifications cannot open a link")

        for invalid in ["", "http://meet.example", "https:///missing-host", "file:///tmp"] {
            precondition(request.currentURL(for: delivered, sequence: 7, urlText: invalid) == nil)
        }
        print("PASS: the current reminder requires an HTTPS URL with a host")
    }
}
