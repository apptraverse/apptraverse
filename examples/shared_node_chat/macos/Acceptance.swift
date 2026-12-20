#if CHAT_ACCEPTANCE
import AppKit

extension ChatHost {
    func installCommands() {
        if ProcessInfo.processInfo.environment["APPTRAVERSE_CHAT_ACCEPTANCE_APPEARANCE"] == "light" {
            NSApp.appearance = NSAppearance(named: .aqua)
        }
        // Test windows intentionally stay behind the user's foreground app.
        // Keep the native test running while those windows hide.
        acceptanceActivity = ProcessInfo.processInfo.beginActivity(
            options: .userInitiatedAllowingIdleSystemSleep, reason: "SharedNode Chat acceptance")
        ATChatEnableAccessibility()
        presenter.published = { [weak self] value in
            DispatchQueue.main.async { self?.emit(value) }
        }
        _ = fcntl(STDIN_FILENO, F_SETFL, fcntl(STDIN_FILENO, F_GETFL) | O_NONBLOCK)
        let source = DispatchSource.makeReadSource(fileDescriptor: STDIN_FILENO, queue: .main)
        source.setEventHandler { [weak self] in self?.readCommands() }
        commandSource = source; source.resume()
    }
    func emit(_ value: [String: Any]) {
        guard !presenter.stopped, let content else { return }
        content.layoutSubtreeIfNeeded()
        var state = value
        // The model's native layout handles are observed through the measured AX frames.
        state.removeValue(forKey: "layout")
        state.removeValue(forKey: "compactLayout")
        state["rendered"] = presenter.messages.joined(separator: "\n")
        state["visible_strings"] = ATChatVisibleStrings(content)
        state["join_enabled"] = ATChatEnabled(content, "chat.join")
        state["role_ready"] = ATChatEnabled(content, presenter.role == .host ? "chat.copy" : "chat.join")
        state["send_enabled"] = ATChatEnabled(content, "chat.send")
        let frame = ATChatFrame(content, "chat.messages")
        state["messages_width"] = frame.width
        state["messages_height"] = frame.height
        state["transcript_viewport"] = ATChatTranscriptViewport(content)
        state["accessibility_content"] = ATChatAccessibilityTree(content)
        state["accessibility_windows"] = NSApp.windows.filter(\.isVisible).map { nativeWindow -> [String: Any] in
            ["title": nativeWindow.title, "controls": ATChatAccessibilityTree(nativeWindow)]
        }
        state["dark_appearance"] = content.effectiveAppearance.bestMatch(from: [.aqua, .darkAqua]) == .darkAqua
        state["application_dark_appearance"] = NSApp.effectiveAppearance.bestMatch(from: [.aqua, .darkAqua]) == .darkAqua
        state["application_hidden"] = NSApp.isHidden
        state["native_zoomed"] = window?.isZoomed
        if let frame = window?.frame {
            state["window_frame"] = [frame.minX, frame.minY, frame.width, frame.height]
        }
        let data = try! JSONSerialization.data(withJSONObject: state)
        print("CHATUI " + String(decoding: data, as: UTF8.self)); fflush(stdout)
    }
    func readCommands() {
        guard !presenter.stopped else { return }
        var bytes = [UInt8](repeating: 0, count: 4096)
        let count = read(STDIN_FILENO, &bytes, bytes.count)
        if count == 0 { commandSource?.cancel(); NSApp.terminate(nil); return }
        if count < 0 { return }
        pending.append(contentsOf: bytes.prefix(count))
        while let end = pending.firstIndex(of: 10) {
            let line = pending.prefix(upTo: end); pending.removeSubrange(...end)
            let command = try! JSONSerialization.jsonObject(with: line) as! [String: String]
            switch command["action"]! {
            case "join", "send":
                let action = command["action"]!
                if action == "join" { presenter.invite = command["text"]! }
                if action == "send" { presenter.input = command["text"]! }
                DispatchQueue.main.async { [weak self] in
                    guard let self, !self.presenter.stopped, let content = self.content else { return }
                    content.layoutSubtreeIfNeeded()
                    precondition(ATChatPress(content, "chat." + action), "SwiftUI button not accessible: " + action)
                }
            case "draft": presenter.input = command["text"]!
            case "scroll-transcript":
                guard let content, let raw = command["fraction"], let fraction = Double(raw),
                      (0...1).contains(fraction) else { preconditionFailure("Invalid transcript scroll") }
                precondition(ATChatScrollTranscript(content, fraction), "Native transcript is unavailable")
            case "checkpoint":
                presenter.checkpoint { ok in
                    print(ok ? "CHATCHECKPOINT PASS" : "CHATCHECKPOINT FAIL"); fflush(stdout)
                }
            case "hide": NSApp.hide(nil)
            case "show": NSApp.unhideWithoutActivation()
            case "snapshot": presenter.refresh()
            case "copy":
                guard let content else { preconditionFailure("Missing chat window") }
                precondition(ATChatPress(content, "chat.copy"), "SwiftUI Copy button is inaccessible")
            case "appearance":
                NSApp.appearance = NSAppearance(named: command["mode"] == "dark" ? .darkAqua : .aqua)
            case "normal-frame":
                guard let window, let screen = window.screen else { preconditionFailure("Missing native screen") }
                // Keep this fixture rectangle inside the work area so cold
                // comparison is independent of normal-placement clamping.
                window.setFrame(screen.visibleFrame.insetBy(dx: screen.visibleFrame.width * 0.2,
                    dy: screen.visibleFrame.height * 0.2), display: true)
                native.report(commit: true)
            case "zoom":
                guard let window, !window.isMiniaturized,
                      !window.styleMask.contains(.fullScreen) else { preconditionFailure("Zoom requires a normal desktop window") }
                window.performZoom(nil)
            case "resize":
                guard let window else { preconditionFailure("Missing chat window") }
                var frame = window.frame
                frame.size.width += 100
                frame.origin.x += 25
                window.setFrame(frame, display: true)
                native.report(commit: true)
            case "screenshot":
                guard let content, content.window != nil else {
                    preconditionFailure("Missing mounted chat content")
                }
                content.layoutSubtreeIfNeeded()
                content.displayIfNeeded()
                let bounds = content.bounds
                guard !bounds.isEmpty, let bitmap = content.bitmapImageRepForCachingDisplay(in: bounds) else {
                    preconditionFailure("Could not allocate a bitmap for the mounted chat content")
                }
                content.cacheDisplay(in: bounds, to: bitmap)
                guard let png = bitmap.representation(using: .png, properties: [:]) else {
                    preconditionFailure("Could not encode the chat content as PNG")
                }
                let path = URL(fileURLWithPath: command["path"]!)
                do {
                    try png.write(to: path, options: .atomic)
                } catch {
                    preconditionFailure("Could not write the chat screenshot: \(error)")
                }
            case "quit": NSApp.terminate(nil)
            default: preconditionFailure("Unknown acceptance command")
            }
        }
    }
}
#endif
