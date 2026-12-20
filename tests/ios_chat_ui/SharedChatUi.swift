import XCTest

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
        app.staticTexts.matching(NSPredicate(format: "label CONTAINS %@", text)).firstMatch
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
}
