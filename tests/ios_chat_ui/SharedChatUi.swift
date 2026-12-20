import XCTest
import UIKit
import Vision

final class SharedChatUi: XCTestCase {
    let app = XCUIApplication(bundleIdentifier: "org.apptraverse.SharedNodeChat.ios")
    func capture(_ name: String) {
        let attachment = XCTAttachment(screenshot: app.screenshot())
        attachment.name = name; attachment.lifetime = .keepAlways; add(attachment)
    }
    func visible(_ text: String, timeout: TimeInterval = 90) {
        XCTAssertTrue(app.staticTexts.matching(NSPredicate(format: "label CONTAINS %@", text)).firstMatch.waitForExistence(timeout: timeout), text)
    }
    func send(_ text: String) {
        let field = app.descendants(matching: .any).matching(identifier: "chat.input").firstMatch
        XCTAssertTrue(field.waitForExistence(timeout: 15))
        let enabled = XCTNSPredicateExpectation(predicate: NSPredicate(format: "enabled == true"), object: field)
        let result = XCTWaiter.wait(for: [enabled], timeout: 180)
        if result != .completed { capture("message-input-disabled") }
        XCTAssertEqual(result, .completed, "Status: \(app.staticTexts["chat.status"].label)")
        field.tap(); field.typeText(text)
        XCTAssertEqual(field.value as? String, text, "Native message edit lost input")
        app.buttons["chat.send"].tap()
    }
    func testJoinDeliveryBackgroundAndColdRestore() throws {
        continueAfterFailure = false
        executionTimeAllowance = 600
        let env = ProcessInfo.processInfo.environment
        let host = try XCTUnwrap(env["CHAT_HOST_UID"])
        let profile = try XCTUnwrap(env["CHAT_PROFILE"])
        let token = try XCTUnwrap(env["CHAT_TOKEN"])
        app.launchArguments = ["--client", "--load-only", "--profile", profile, "--name", "iPhoneTest"]
        app.launch()
        let invite = app.textFields["chat.invite"]
        XCTAssertTrue(invite.waitForExistence(timeout: 20))
        invite.tap(); invite.typeText(host)
        XCTAssertEqual(invite.value as? String, host, "Native host edit lost input")
        let join = app.buttons["chat.join"]
        XCTAssertEqual(XCTWaiter.wait(for: [XCTNSPredicateExpectation(predicate: NSPredicate(format: "enabled == true"), object: join)], timeout: 180), .completed)
        join.tap()
        send(token + " phone-first")
        visible(token + " Mac reply: Привет 🌍 你好")
        capture("iphone-unicode-delivery")
        XCTAssertTrue(app.scrollViews["chat.participants"].exists)
        visible("MacHost", timeout: 15); visible("iPhoneTest", timeout: 15)
        XCUIDevice.shared.orientation = .landscapeLeft
        capture("iphone-landscape")
        XCUIDevice.shared.orientation = .portrait
        send(token + " before-background")
        XCUIDevice.shared.press(.home)
        XCTAssertTrue(app.wait(for: .runningBackground, timeout: 15))
        // Gives the host time to send while the iOS scene is inactive.
        let foregroundDelay = expectation(description: "background interval")
        DispatchQueue.main.asyncAfter(deadline: .now() + 6) { foregroundDelay.fulfill() }
        wait(for: [foregroundDelay], timeout: 10)
        app.activate()
        visible(token + " sent while phone backgrounded")
        visible(token + " phone-first", timeout: 10)
        send(token + " phone-after-background")
        visible(token + " Mac confirms background")
        capture("iphone-after-background")
        app.terminate()
        app.launch()
        visible(token + " phone-first")
        visible(token + " sent while phone backgrounded")
        XCTAssertFalse(app.buttons["chat.join"].isEnabled)
        send(token + " phone-after-restart")
        visible(token + " Mac confirms restart")
        capture("iphone-cold-restore")
        app.terminate()
    }
}

final class LocalSharedChatUi: XCTestCase {
    private let app = XCUIApplication(bundleIdentifier: "org.apptraverse.SharedNodeChat.ios.acceptance")
    private let hostID = "00000000-0000-4000-8000-000000000001"
    private let probe = "fixture keyboard message"
    private let reply = "fixture peer: Здравствуйте 🌎 世界"
    private let draft = "fixture unsent draft"

    override func setUp() {
        super.setUp()
        continueAfterFailure = false
        executionTimeAllowance = 180
        XCUIDevice.shared.orientation = .portrait
    }

    override func tearDown() {
        if app.state != .notRunning { app.terminate() }
        XCUIDevice.shared.orientation = .portrait
        super.tearDown()
    }

    private func control(_ name: String) -> XCUIElement {
        app.descendants(matching: .any).matching(identifier: "chat." + name).firstMatch
    }

    private func waitUntilEnabled(_ control: XCUIElement) {
        let expected = XCTNSPredicateExpectation(
            predicate: NSPredicate(format: "exists == true AND enabled == true"), object: control)
        XCTAssertEqual(XCTWaiter.wait(for: [expected], timeout: 20), .completed, app.debugDescription)
    }

    private func message(_ text: String) -> XCUIElement {
        app.descendants(matching: .any).matching(NSPredicate(
            format: "(identifier == %@ AND value CONTAINS %@) OR label CONTAINS %@",
            "chat.messages", text, text)).firstMatch
    }

    private func capture(_ name: String) {
        let screenshot = XCTAttachment(screenshot: app.screenshot())
        screenshot.name = name
        screenshot.lifetime = .keepAlways
        add(screenshot)
        let tree = XCTAttachment(string: app.debugDescription)
        tree.name = name + "-accessibility"
        tree.lifetime = .keepAlways
        add(tree)
    }

    func testKeyboardDeliveryBackgroundAndColdRestart() {
        app.launchArguments = ["--client", "--name", "Fixture iPhone", "--load-only",
                               "-AppleLanguages", "(en)", "-AppleLocale", "en_US"]
        app.launch()
        let invite = control("invite"), join = control("join")
        let input = control("input"), send = control("send")
        waitUntilEnabled(join)
        XCTAssertFalse(control("copy").exists)
        XCTAssertFalse(send.isEnabled)
        XCTAssertTrue(control("participants").exists)
        XCTAssertTrue(control("messages").exists)
        XCTAssertTrue(control("status").exists)
        capture("client-before-join")

        invite.tap()
        invite.typeText(hostID)
        XCTAssertEqual(invite.value as? String, hostID)
        join.tap()
        waitUntilEnabled(input)
        XCTAssertFalse(join.isEnabled)
        input.tap()
        input.typeText(probe)
        XCTAssertEqual(input.value as? String, probe)
        input.typeText("\n")
        XCTAssertTrue(message(reply).waitForExistence(timeout: 20), app.debugDescription)
        XCTAssertTrue(message(probe).exists)
        XCTAssertTrue(message("Fixture Host").exists)
        capture("client-unicode-conversation")

        XCUIDevice.shared.orientation = .landscapeLeft
        capture("client-landscape")
        XCUIDevice.shared.orientation = .portrait
        input.tap()
        input.typeText(draft)
        XCTAssertEqual(input.value as? String, draft)
        XCUIDevice.shared.press(.home)
        XCTAssertTrue(app.wait(for: .runningBackground, timeout: 15))
        app.activate()
        XCTAssertTrue(message(reply).waitForExistence(timeout: 10))
        XCTAssertFalse(join.isEnabled)
        waitUntilEnabled(input)
        XCTAssertEqual(input.value as? String, draft, "The native draft should survive ordinary deactivation")
        XCTAssertTrue(app.descendants(matching: .any).matching(identifier: "chat.send").count == 1)
        capture("client-after-background")

        app.terminate()
        app.launch()
        waitUntilEnabled(join)
        XCTAssertFalse(message(probe).exists)
        XCTAssertFalse(message(reply).exists)
        XCTAssertFalse(send.isEnabled)
        XCTAssertTrue(input.exists)
        let coldDraft = input.value as? String ?? ""
        XCTAssertTrue(coldDraft.isEmpty || coldDraft == input.placeholderValue,
                      "A cold launch should clear the unsent draft")
        capture("client-cold-empty")
        invite.tap()
        invite.typeText(hostID + "\n")
        waitUntilEnabled(input)
        input.tap()
        input.typeText("fixture button message")
        XCTAssertEqual(input.value as? String, "fixture button message")
        waitUntilEnabled(send)
        send.tap()
        XCTAssertTrue(message("fixture button message").waitForExistence(timeout: 10))
        capture("client-cold-reopen")
    }

    func testHostCompositionAndCopy() {
        app.launchArguments = ["--host", "--name", "Fixture iPhone Host", "--load-only",
                               "-AppleLanguages", "(en)", "-AppleLocale", "en_US"]
        app.launch()
        let copy = control("copy")
        waitUntilEnabled(copy)
        waitUntilEnabled(control("send"))
        XCTAssertFalse(control("join").exists)
        XCTAssertFalse(control("invite").exists)
        XCTAssertTrue(control("participants").exists)
        XCTAssertTrue(control("messages").exists)
        XCTAssertEqual(app.descendants(matching: .any).matching(identifier: "chat.copy").count, 1)
        copy.tap()
        XCTAssertTrue(message("Aether ID copied").waitForExistence(timeout: 10), app.debugDescription)
        capture("host-copy")
    }

    private typealias VisibleRow = (marker: String, number: Int, top: CGFloat, textHeight: CGFloat)

    private struct TranscriptSample {
        let image: UIImage
        let lines: [String]
        let rows: [VisibleRow]
    }

    private enum TranscriptCaptureError: Error {
        case invalidViewport(CGRect, CGRect)
        case missingScreenshotImage
        case invalidPixelScale(CGFloat, CGFloat)
        case missingCrop(CGRect)
    }

    private func sampleTranscript() throws -> TranscriptSample {
        let appFrame = app.frame
        let viewport = control("messages").frame
        let visible = viewport.intersection(appFrame)
        guard !appFrame.isInfinite, !viewport.isInfinite, !visible.isNull, !visible.isEmpty else {
            throw TranscriptCaptureError.invalidViewport(appFrame, viewport)
        }

        // Crop the displayed application pixels. The native text view's AX
        // value covers the whole scroll document, including invisible rows.
        let screenshot = app.screenshot().image
        let upright = screenshot.imageOrientation == .up ? screenshot :
            UIGraphicsImageRenderer(size: screenshot.size).image { _ in
                screenshot.draw(in: CGRect(origin: .zero, size: screenshot.size))
            }
        guard let screen = upright.cgImage else { throw TranscriptCaptureError.missingScreenshotImage }
        let scaleX = CGFloat(screen.width) / appFrame.width
        let scaleY = CGFloat(screen.height) / appFrame.height
        guard scaleX.isFinite, scaleY.isFinite, scaleX > 0, scaleY > 0,
              abs(scaleX - scaleY) <= max(scaleX, scaleY) * 0.02 else {
            throw TranscriptCaptureError.invalidPixelScale(scaleX, scaleY)
        }
        let pixels = CGRect(x: (visible.minX - appFrame.minX) * scaleX,
                            y: (visible.minY - appFrame.minY) * scaleY,
                            width: visible.width * scaleX, height: visible.height * scaleY).integral
        guard let image = screen.cropping(to: pixels) else { throw TranscriptCaptureError.missingCrop(pixels) }
        let request = VNRecognizeTextRequest()
        request.recognitionLevel = .accurate
        request.recognitionLanguages = ["en-US"]
        try VNImageRequestHandler(cgImage: image, options: [:]).perform([request])
        let height = CGFloat(image.height)
        let top = pixels.minY - (viewport.minY - appFrame.minY) * scaleY
        let recognized = (request.results ?? []).compactMap { observation -> (String, CGRect)? in
            guard let text = observation.topCandidates(1).first?.string else { return nil }
            return (text, observation.boundingBox)
        }.sorted { $0.1.maxY > $1.1.maxY }
        let rows = recognized.compactMap { line, bounds -> VisibleRow? in
            let text = line.lowercased().split(whereSeparator: \.isWhitespace).joined(separator: " ")
            guard let marker = text.range(of: #"\bfixture scroll row \d+\b"#, options: .regularExpression),
                  let number = text[marker].split(separator: " ").last.flatMap({ Int($0) }) else {
                return nil
            }
            return (String(text[marker]), number, top + (1 - bounds.maxY) * height,
                    bounds.height * height)
        }
        return TranscriptSample(image: UIImage(cgImage: image), lines: recognized.map { $0.0 }, rows: rows)
    }

    private func waitForVisibleTranscriptRow(_ evidence: String,
                                             select: ([VisibleRow]) -> VisibleRow?) -> VisibleRow? {
        let deadline = ProcessInfo.processInfo.systemUptime + 15
        var latest: TranscriptSample?
        var lastError: Error?
        repeat {
            do {
                let sample = try sampleTranscript()
                if let row = select(sample.rows) { return row }
                latest = sample
                lastError = nil
            } catch {
                lastError = error
            }
            RunLoop.current.run(until: Date().addingTimeInterval(0.25))
        } while ProcessInfo.processInfo.systemUptime < deadline

        if let latest {
            let attachment = XCTAttachment(image: latest.image)
            attachment.name = evidence + "-viewport"
            attachment.lifetime = .keepAlways
            add(attachment)
        }
        let lines = latest?.lines.joined(separator: "\n") ?? "No transcript pixels recognized"
        let details = lastError.map { "\(lines)\nCapture error: \($0)" } ?? lines
        let attachment = XCTAttachment(string: details)
        attachment.name = evidence + "-ocr"
        attachment.lifetime = .keepAlways
        add(attachment)
        return nil
    }

    private func waitForTranscriptRow(_ expected: VisibleRow, evidence: String) -> Bool {
        // Restoration aligns the first visual line. A swipe may have
        // initially left part of that line clipped at the top.
        guard let restored = waitForVisibleTranscriptRow(evidence, select: { rows in
            rows.first { $0.marker == expected.marker && abs($0.top - expected.top) <= expected.textHeight * 1.5 }
        }) else { return false }
        print("Restored visible \(restored.marker) at \(restored.top), expected \(expected.top)")
        return true
    }

    private func joinFixture() {
        let invite = control("invite"), join = control("join")
        waitUntilEnabled(join)
        invite.tap()
        invite.typeText(hostID)
        join.tap()
        waitUntilEnabled(control("input"))
    }

    func testTranscriptScrollBackgroundAndColdRejoin() throws {
        let finalRow = "fixture scroll row 18"
        app.launchArguments = ["--client", "--name", "Fixture iPhone Scroll", "--load-only",
                               "-AppleLanguages", "(en)", "-AppleLocale", "en_US"]
        app.launchEnvironment["APPTRAVERSE_CHAT_ACCEPTANCE_SCROLL_FIXTURE"] = "1"
        app.launch()
        joinFixture()
        let input = control("input")
        input.tap()
        input.typeText("fixture seed scroll history\n")
        XCTAssertTrue(message(finalRow).waitForExistence(timeout: 30))
        let transcript = control("messages")
        let tail = try XCTUnwrap(waitForVisibleTranscriptRow("transcript-tail") { rows in
            rows.contains { $0.marker == finalRow } ? rows.first : nil
        }, "The last fixture row must be visible before scrolling")
        var earlier: VisibleRow?
        for _ in 0..<3 {
            transcript.swipeDown()
            if let first = try? sampleTranscript().rows.first, first.number < tail.number {
                earlier = first
                break
            }
        }
        let anchored = try XCTUnwrap(earlier)
        XCTAssertLessThan(anchored.number, tail.number, "A native swipe must show earlier messages")
        print("Anchored visible \(anchored.marker) at \(anchored.top), tail showed \(tail.marker)")
        capture("transcript-anchored")

        XCUIDevice.shared.press(.home)
        let background = XCTNSPredicateExpectation(predicate: NSPredicate { [app] _, _ in
            let state = app.state
            return state == .runningBackground || state == .runningBackgroundSuspended
        }, object: nil)
        XCTAssertEqual(XCTWaiter.wait(for: [background], timeout: 15), .completed,
                       "Expected the live fixture to enter the background, got \(app.state)")
        app.activate()
        XCTAssertTrue(message(finalRow).waitForExistence(timeout: 20))
        XCTAssertTrue(waitForTranscriptRow(anchored, evidence: "transcript-background-mismatch"),
                      "Background and foreground must preserve the visible transcript")
        capture("transcript-after-background")

        app.terminate()
        app.launch()
        waitUntilEnabled(control("join"))
        XCTAssertFalse(message(finalRow).exists)
        capture("transcript-cold-empty")
        joinFixture()
        XCTAssertTrue(message(finalRow).waitForExistence(timeout: 30))
        XCTAssertTrue(waitForTranscriptRow(anchored, evidence: "transcript-cold-mismatch"),
                      "Rejoining the original peer must restore the visible transcript")
        capture("transcript-cold-restored")
    }
}
