"""Real Chromium regression: native S0 USER -> edit/undo/redo -> pagehide -> cold reopen.

Requires Python Playwright and its Chromium (or --channel chrome). The HTTP server
serves an existing Web build; the native fixture writer creates an isolated seed.
"""
import argparse
import functools
import http.server
import pathlib
import subprocess
import tempfile
import threading
import uuid

from playwright.sync_api import sync_playwright


class Response(http.server.SimpleHTTPRequestHandler):
    def end_headers(self):
        self.send_header("Cross-Origin-Opener-Policy", "same-origin")
        self.send_header("Cross-Origin-Embedder-Policy", "require-corp")
        super().end_headers()

    def log_message(self, *_args):
        pass


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--web-build", type=pathlib.Path, required=True,
                        help="CMake Web build root, or directory containing index.html")
    parser.add_argument("--fixture-writer", type=pathlib.Path, required=True,
                        help="Native apptraverse_shared_editor_legacy_fixture executable")
    parser.add_argument("--channel", help="Installed Chromium channel, e.g. chrome")
    args = parser.parse_args()
    web = args.web_build.resolve()
    if not (web / "index.html").is_file():
        web = web / "examples" / "shared_editor" / "web"
    if not (web / "index.html").is_file():
        parser.error("--web-build has no shared editor index.html")
    writer = args.fixture_writer.resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix="shared-editor-cold-") as temporary:
        seed_profile = pathlib.Path(temporary) / "fixture"
        subprocess.run([str(writer), str(seed_profile)], check=True, timeout=45)
        seed = (seed_profile / "user.bin").read_bytes()
        server = http.server.ThreadingHTTPServer(
            ("127.0.0.1", 0), functools.partial(Response, directory=str(web)))
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        try:
            run_browser(server.server_port, seed, args.channel)
        finally:
            server.shutdown()
            server.server_close()
            thread.join()


def run_browser(port, seed, channel):
    with sync_playwright() as engine:
        launch = {"headless": True, "args": [
            "--disable-background-networking",
            "--proxy-server=http://127.0.0.1:1",
            "--proxy-bypass-list=127.0.0.1",
        ]}
        if channel:
            launch["channel"] = channel
        browser = engine.chromium.launch(**launch)
        try:
            context = browser.new_context(service_workers="block")
            fixture_origin = f"http://127.0.0.1:{port}/"
            context.route("**/*", lambda route: route.continue_()
                          if route.request.url.startswith(fixture_origin) else route.abort())
            # A routed socket stays mocked unless connected to its server.
            context.route_web_socket("**/*", lambda _socket: None)
            page = context.new_page()
            errors = []
            page.on("pageerror", lambda error: errors.append(str(error)))
            control = lambda number: page.locator(
                f"[data-apptraverse-control-id='{number}']")
            profile = "cold-" + uuid.uuid4().hex
            base = (f"http://127.0.0.1:{port}/index.html?name=ColdAcceptance"
                    "&role=host&profile=")

            def boot(key):
                page.goto(base + key, wait_until="domcontentloaded", timeout=80000)
                control(206).wait_for(timeout=65000)

            def expect(value):
                page.wait_for_function(
                    "value => document.querySelector("
                    "'[data-apptraverse-control-id=\"206\"]').value === value",
                    arg=value, timeout=20000)

            boot("seed-" + profile)
            page.evaluate("""async ({data, profile}) => {
                const fs = Module.FS;
                fs.mkdirTree('/shared-editor/' + profile + '/replica');
                fs.writeFile('/shared-editor/' + profile + '/replica/user.bin',
                             new Uint8Array(data));
                await new Promise((ok, bad) => fs.syncfs(false,
                    error => error ? bad(error) : ok()));
            }""", {"data": list(seed), "profile": profile})
            boot(profile)
            original = "legacy \U0001f30d"
            expect(original)
            control(206).focus()
            control(206).press("Control+End")
            control(206).press("X")
            expect(original + "X")
            control(204).click()
            expect(original)
            control(205).click()
            expect(original + "X")
            # Navigate the real page away immediately after the accepted redo;
            # no test-side syncfs/checkpoint may hide a missing lifecycle flush.
            page.goto("about:blank")
            boot(profile)
            expect(original + "X")
            if errors:
                raise AssertionError("Browser runtime errors: " + "; ".join(errors))
            print("PASS native S0 USER, Unicode edit/Undo/Redo, real pagehide and IndexedDB cold reopen")
        finally:
            browser.close()


if __name__ == "__main__":
    main()
