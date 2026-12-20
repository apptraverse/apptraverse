import ImageIO
import XCTest

final class AppTraverseIosUi: XCTestCase {
    override func setUp() {
        continueAfterFailure = false
        XCUIDevice.shared.orientation = .portrait
    }

    private func assertPage(_ title: String, in app: XCUIApplication) {
        let heading = app.descendants(matching: .any)["catalog-page-title"].firstMatch
        let updated = XCTNSPredicateExpectation(predicate: NSPredicate { _, _ in
            app.navigationBars[title].exists || (heading.exists && heading.label == title)
        }, object: nil)
        XCTAssertEqual(XCTWaiter.wait(for: [updated], timeout: 20), .completed)
    }

    private func row(_ label: String, in app: XCUIApplication) -> XCUIElement {
        app.descendants(matching: .any).matching(NSPredicate(
            format: "identifier BEGINSWITH %@ AND label CONTAINS %@", "row-", label)).firstMatch
    }

    private struct CatalogScrollPosition {
        let row: String
        let offset: CGFloat

        func matches(_ other: Self, tolerance: CGFloat) -> Bool {
            row == other.row && abs(offset - other.offset) <= tolerance
        }
    }

    private func catalogList(in app: XCUIApplication) -> XCUIElement {
        let identifier = NSPredicate(format: "identifier MATCHES %@", "list-[0-9]+")
        let scroll = app.scrollViews.matching(identifier).firstMatch
        if scroll.exists { return scroll }
        let wrapper = app.descendants(matching: .any).matching(identifier).firstMatch
        let nestedScroll = wrapper.scrollViews.firstMatch
        return nestedScroll.exists ? nestedScroll : wrapper
    }

    private func catalogScrollPosition(list: XCUIElement) -> CatalogScrollPosition? {
        // A lazy list can mount or unmount rows while a gesture decelerates.
        // Read row and viewport geometry from the same accessibility snapshot.
        guard let snapshot = try? list.snapshot(), !snapshot.frame.isEmpty else { return nil }
        let viewport = snapshot.frame
        func visibleRows(in element: any XCUIElementSnapshot) -> [(row: String, frame: CGRect)] {
            if element.identifier.hasPrefix("row-"), element.frame.intersection(viewport).height > 0.5 {
                return [(element.identifier, element.frame)]
            }
            return element.children.flatMap(visibleRows(in:))
        }
        let visible = visibleRows(in: snapshot).sorted { $0.frame.minY < $1.frame.minY }
        guard let top = visible.first else { return nil }
        var offset = max(0, viewport.minY - top.frame.minY)
        if abs(top.frame.minY - viewport.minY) < 1, let next = visible.dropFirst().first,
           next.frame.minY >= viewport.minY, next.frame.maxY <= viewport.maxY {
            // The accessibility frame can be clipped to the list viewport.
            // Catalog rows in this fixture have identical one-line heights.
            offset = max(offset, next.frame.height - top.frame.height)
        }
        return CatalogScrollPosition(row: top.row, offset: offset)
    }

    private func waitForCatalogScrollPosition(list: XCUIElement, timeout: TimeInterval,
                                              accepts: @escaping (CatalogScrollPosition) -> Bool)
        -> CatalogScrollPosition? {
        var previous: CatalogScrollPosition?
        var settled: CatalogScrollPosition?
        let stable = XCTNSPredicateExpectation(predicate: NSPredicate { _, _ in
            guard let position = self.catalogScrollPosition(list: list),
                  accepts(position) else {
                previous = nil
                return false
            }
            defer { previous = position }
            if let previous, previous.matches(position, tolerance: 0.5) {
                settled = position
                return true
            }
            return false
        }, object: nil)
        return XCTWaiter.wait(for: [stable], timeout: timeout) == .completed ? settled : nil
    }

    private func launchMountedCatalog(_ app: XCUIApplication, arguments: [String]) -> String {
        let checkpointID = UUID().uuidString
        app.launchArguments = arguments + ["--checkpoint-id", checkpointID]
        print("Mounted catalog \(arguments.joined(separator: " ")) --checkpoint-id \(checkpointID)")
        app.launch()
        return checkpointID
    }

    private func backgroundAndTerminateCatalog(_ app: XCUIApplication, checkpointID: String) {
        let checkpoint = XCTDarwinNotificationExpectation(
            notificationName: "org.apptraverse.WindowCatalog.acceptance.checkpoint.\(checkpointID)")
        let background = XCTNSPredicateExpectation(predicate: NSPredicate { _, _ in
            app.state == .runningBackground || app.state == .runningBackgroundSuspended
        }, object: nil)
        XCUIDevice.shared.press(.home)
        XCTAssertEqual(XCTWaiter.wait(for: [background], timeout: 15), .completed,
                       "The app did not reach the system background.")
        if XCTWaiter.wait(for: [checkpoint], timeout: 15) != .completed {
            print("Checkpoint notification was not observed. The next launch requires the saved receipt.")
        }
        app.terminate()
        XCTAssertEqual(app.state, .notRunning)
    }

    func testWindowCatalogMountedScrollRestoresAfterColdLaunch() throws {
        try XCTSkipUnless(ProcessInfo.processInfo.environment["APPTRAVERSE_TEST_CATALOG_SCROLL"] == "1",
                         "Requires the dedicated embedded WindowCatalog acceptance app.")
        let bundle = ProcessInfo.processInfo.environment["APPTRAVERSE_TEST_CATALOG_SCROLL_BUNDLE"] ??
            "org.apptraverse.WindowCatalog.ios.acceptance.debug"
        XCTAssertTrue(["org.apptraverse.WindowCatalog.ios.acceptance.debug",
                       "org.apptraverse.WindowCatalog.ios.acceptance.loadonly"].contains(bundle))
        let app = XCUIApplication(bundleIdentifier: bundle)
        let recipient = "xcui-scroll-" + UUID().uuidString
        let donor = "xcui-scroll-" + UUID().uuidString
        let recipientArguments = ["--mounted-scroll", "--run-id", recipient]
        let recipientCheckpoint = launchMountedCatalog(app, arguments: recipientArguments)
        defer { app.terminate() }
        assertPage("Window Catalog", in: app)

        // Each Add opens a new page. Revisit the catalog by sending its normal
        // navigation gesture. Seed more rows than fit on a full-height screen.
        let rowHeight: CGFloat = 44
        let rowCount = Int((app.frame.height / rowHeight).rounded(.up)) + 5
        for number in 1...rowCount {
            app.buttons["Add"].tap()
            assertPage("Window \(number)", in: app)
            app.swipeUp()
            assertPage("Window Catalog", in: app)
        }

        let list = catalogList(in: app)
        XCTAssertTrue(list.waitForExistence(timeout: 15))
        let initial = try XCTUnwrap(waitForCatalogScrollPosition(list: list, timeout: 10) {
            $0.offset < 1
        }, "The isolated list must start unscrolled.")
        var scrolled: CatalogScrollPosition?
        for distance: CGFloat in [109, 31, -29, 53] {
            let start = list.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.6))
            let end = start.withOffset(CGVector(dx: 0, dy: -distance))
            start.press(forDuration: 0.1, thenDragTo: end, withVelocity: .slow, thenHoldForDuration: 0.35)
            scrolled = waitForCatalogScrollPosition(list: list, timeout: 4) {
                $0.offset >= 6 && !$0.matches(initial, tolerance: 2)
            }
            if scrolled != nil { break }
        }
        let saved = try XCTUnwrap(scrolled, "A real drag must leave a partially visible top row.")
        XCTContext.runActivity(named: "Scrolled to \(saved.row), \(saved.offset) points from its top") {
            let attachment = XCTAttachment(screenshot: app.screenshot())
            attachment.lifetime = .keepAlways
            $0.add(attachment)
        }

        backgroundAndTerminateCatalog(app, checkpointID: recipientCheckpoint)
        let coldCheckpoint = launchMountedCatalog(app, arguments: recipientArguments +
            ["--require-checkpoint", recipientCheckpoint])
        assertPage("Window Catalog", in: app)
        let restoredList = catalogList(in: app)
        let restored = try XCTUnwrap(waitForCatalogScrollPosition(list: restoredList, timeout: 20) {
            $0.matches(saved, tolerance: 2)
        }, "The cold list did not restore \(saved.row) at \(saved.offset) points. " +
            "Observed \(String(describing: catalogScrollPosition(list: restoredList))).")
        XCTContext.runActivity(named: "Cold launch restored \(restored.row), \(restored.offset) points from its top") {
            let attachment = XCTAttachment(screenshot: app.screenshot())
            attachment.lifetime = .keepAlways
            $0.add(attachment)
        }

        backgroundAndTerminateCatalog(app, checkpointID: coldCheckpoint)
        let donorCheckpoint = launchMountedCatalog(app, arguments: [
            "--mounted-scroll", "--run-id", donor, "--seed-user-from", recipient,
            "--require-source-checkpoint", coldCheckpoint,
        ])
        assertPage("Window Catalog", in: app)
        let donorList = catalogList(in: app)
        let donorInitial = try XCTUnwrap(waitForCatalogScrollPosition(list: donorList, timeout: 20) {
            $0.matches(initial, tolerance: 2)
        }, "Copying USER into a fresh donor must preserve the rows and start at the default list position.")
        XCTAssertFalse(donorInitial.matches(restored, tolerance: 2))
        let importedTitle = "Window \(rowCount + 1)"
        app.buttons["Add"].tap()
        assertPage(importedTitle, in: app)
        app.swipeUp()
        assertPage("Window Catalog", in: app)
        _ = try XCTUnwrap(waitForCatalogScrollPosition(list: catalogList(in: app), timeout: 20) {
            !$0.matches(restored, tolerance: 2)
        }, "The donor must have a different mounted scroll position when its USER is saved.")
        backgroundAndTerminateCatalog(app, checkpointID: donorCheckpoint)

        _ = launchMountedCatalog(app, arguments: recipientArguments + [
            "--import-user-from", donor, "--require-checkpoint", coldCheckpoint,
            "--require-source-checkpoint", donorCheckpoint,
        ])
        assertPage("Window Catalog", in: app)
        let importedList = catalogList(in: app)
        let retained = try XCTUnwrap(waitForCatalogScrollPosition(list: importedList, timeout: 20) {
            $0.matches(saved, tolerance: 2)
        }, "Importing donor USER must retain the recipient's mounted list position.")
        XCTContext.runActivity(named: "Donor USER imported. Recipient retained \(retained.row) at \(retained.offset) points") {
            let attachment = XCTAttachment(screenshot: app.screenshot())
            attachment.lifetime = .keepAlways
            $0.add(attachment)
        }
        let importedRow = row(importedTitle, in: app)
        for _ in 0..<6 where !importedRow.isHittable {
            importedList.swipeUp()
        }
        XCTAssertTrue(importedRow.isHittable, "The added donor row must appear in the recipient's mounted catalog.")
    }

    private func brightness(of element: XCUIElement) -> Double? {
        let png = element.screenshot().pngRepresentation
        guard let source = CGImageSourceCreateWithData(png as CFData, nil),
              let image = CGImageSourceCreateImageAtIndex(source, 0, nil),
              let sample = image.cropping(to: CGRect(x: image.width / 8, y: image.height / 2,
                                                    width: 1, height: 1)) else { return nil }
        var pixel = [UInt8](repeating: 0, count: 4)
        return pixel.withUnsafeMutableBytes { bytes in
            guard let context = CGContext(data: bytes.baseAddress, width: 1, height: 1,
                                          bitsPerComponent: 8, bytesPerRow: 4,
                                          space: CGColorSpaceCreateDeviceRGB(),
                                          bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue) else { return nil }
            context.draw(sample, in: CGRect(x: 0, y: 0, width: 1, height: 1))
            return (0..<3).map { Double(bytes[$0]) }.reduce(0, +) / 765
        }
    }

    func testSettingsThemeAppliesWhileOpen() throws {
        let app = XCUIApplication(bundleIdentifier: "org.apptraverse.WindowCatalog.ios")
        app.launch()
        assertPage("Window Catalog", in: app)
        app.buttons["catalog-settings"].tap()
        assertPage("Settings", in: app)

        let bar = app.navigationBars["Settings"]
        let systemIsDark = try XCTUnwrap(brightness(of: bar)) < 0.5
        for (theme, isDark) in [("Light", false), ("Dark", true), ("From system", systemIsDark)] {
            app.buttons[theme].tap()
            let applied = XCTNSPredicateExpectation(predicate: NSPredicate { _, _ in
                guard bar.exists, let brightness = self.brightness(of: bar) else { return false }
                return isDark ? brightness < 0.3 : brightness > 0.7
            }, object: nil)
            XCTAssertEqual(XCTWaiter.wait(for: [applied], timeout: 8), .completed, theme)
        }
        app.buttons["settings-done"].tap()
    }

    func testSettingsRemainOpenAcrossBackgrounding() {
        let app = XCUIApplication(bundleIdentifier: "org.apptraverse.WindowCatalog.ios")
        app.launch()
        let done = app.buttons["settings-done"]
        if !done.exists {
            assertPage("Window Catalog", in: app)
            app.buttons["catalog-settings"].tap()
        }
        assertPage("Settings", in: app)

        XCUIDevice.shared.press(.home)
        app.activate()
        assertPage("Settings", in: app)
        XCTAssertTrue(app.staticTexts["Theme"].exists)

        done.tap()
        assertPage("Window Catalog", in: app)
        XCUIDevice.shared.press(.home)
        app.activate()
        assertPage("Window Catalog", in: app)
        XCTAssertTrue(app.buttons["catalog-settings"].isHittable)
        XCTAssertFalse(done.exists)
    }

    func testWindowCatalogPagesAndRotation() {
        let app = XCUIApplication(bundleIdentifier: "org.apptraverse.WindowCatalog.ios")
        app.launch()
        assertPage("Window Catalog", in: app)
        let settings = app.buttons["catalog-settings"]
        settings.tap()
        assertPage("Settings", in: app)
        XCTAssertTrue(app.staticTexts["Theme"].exists)
        XCTAssertTrue(app.staticTexts["Language"].exists)
        app.buttons["settings-done"].tap()
        assertPage("Window Catalog", in: app)
        let add = app.buttons["Add"]
        XCTAssertTrue(add.isHittable)
        let portraitFrame = add.frame
        XCUIDevice.shared.orientation = .landscapeLeft
        let moved = XCTNSPredicateExpectation(predicate: NSPredicate { _, _ in
            app.frame.width > app.frame.height && add.frame.minX > portraitFrame.minX + 80
        }, object: nil)
        XCTAssertEqual(XCTWaiter.wait(for: [moved], timeout: 20), .completed)
        XCUIDevice.shared.orientation = .portrait

        add.tap()
        assertPage("Window 1", in: app)
        XCTAssertFalse(settings.exists)
        app.swipeUp()
        assertPage("Window Catalog", in: app)
        add.tap()
        assertPage("Window 2", in: app)

        app.swipeLeft()
        assertPage("Window Catalog", in: app)
        app.swipeLeft()
        assertPage("Window 1", in: app)
        app.swipeLeft()
        assertPage("Window 2", in: app)
        app.swipeRight()
        assertPage("Window 1", in: app)
        app.swipeUp()
        assertPage("Window Catalog", in: app)
        app.swipeRight()
        assertPage("Window 2", in: app)
        app.swipeUp()
        assertPage("Window Catalog", in: app)

        let firstRow = row("Window 1", in: app)
        XCTAssertTrue(firstRow.waitForExistence(timeout: 10))
        firstRow.tap()
        let selected = XCTNSPredicateExpectation(predicate: NSPredicate { _, _ in
            firstRow.isSelected
        }, object: nil)
        XCTAssertEqual(XCTWaiter.wait(for: [selected], timeout: 10), .completed)
        firstRow.doubleTap()
        assertPage("Window 1", in: app)

        app.buttons["Close"].tap()
        app.swipeUp()
        assertPage("Window Catalog", in: app)
        XCTAssertTrue(row("Closed", in: app).exists)
        app.buttons["Open"].tap()
        assertPage("Window 1", in: app)
        app.swipeUp()
        app.buttons["Delete"].tap()
        let deleted = XCTNSPredicateExpectation(predicate: NSPredicate { _, _ in
            !firstRow.exists
        }, object: nil)
        XCTAssertEqual(XCTWaiter.wait(for: [deleted], timeout: 10), .completed)
    }

    func testMinimalAppControlsAndDetail() {
        let app = XCUIApplication(bundleIdentifier: "com.apptraverse.minimalapp.ios")
        app.launch()
        assertPage("Minimal App", in: app)

        let rowB = row("Row B", in: app)
        XCTAssertTrue(rowB.waitForExistence(timeout: 10))
        rowB.doubleTap()
        assertPage("Activated Row B", in: app)
        app.buttons["Apply"].tap()
        assertPage("Applied", in: app)
        XCTAssertFalse(app.buttons["Apply"].isEnabled)

        app.buttons["Open Detail"].tap()
        assertPage("Detail Panel", in: app)
        XCTAssertTrue(app.buttons["Apply"].isEnabled)
        XCTAssertTrue(app.buttons["Close Detail"].isHittable)
        app.buttons["Close Detail"].tap()
        assertPage("Applied", in: app)
        XCTAssertFalse(app.buttons["Apply"].isEnabled)
    }
}
