#!/usr/bin/env python3
"""Exercise the WebAssembly chat with a real browser and a local SharedNode peer."""

import argparse
import re
import time
from pathlib import Path
from urllib.parse import urlencode, urljoin, urlsplit

from playwright.sync_api import expect, sync_playwright


GUI_UID = "00000000-0000-4000-8000-000000000001"
PEER_UID = "00000000-0000-4000-8000-000000000002"
PEER = "Local fixture peer"
LOOPBACK_HOSTS = {"localhost", "127.0.0.1", "::1"}
S0_UI_MOUNT = "/shared-chat-ui-s0"
LEGACY_UI_MOUNT = "/shared-ui"


def control(page, control_id):
    return page.locator(f'[data-apptraverse-control-id="{control_id}"]')


def wait_for_chat(page):
    expect(control(page, 107)).to_be_visible(timeout=90_000)
    assert page.evaluate("typeof Module._SharedFixturePreparePeer === 'function'")


def legacy_local_file(page, profile, seed=False):
    return page.evaluate(
        """([mount, profile, seed]) => new Promise((resolve, reject) => {
          const request = indexedDB.open(mount, 21);
          request.onerror = () => reject(request.error);
          request.onupgradeneeded = () => {
            const entries = request.result.createObjectStore('FILE_DATA');
            entries.createIndex('timestamp', 'timestamp');
          };
          request.onsuccess = () => {
            const db = request.result;
            const transaction = db.transaction('FILE_DATA', seed ? 'readwrite' : 'readonly');
            const entries = transaction.objectStore('FILE_DATA');
            const profilePath = mount + '/' + profile;
            const localPath = profilePath + '/local';
            const file = localPath + '/user.bin';
            transaction.onerror = () => { db.close(); reject(transaction.error); };
            if (seed) {
              const timestamp = new Date();
              const directory = {mode: 0o40755, timestamp};
              entries.put(directory, profilePath);
              entries.put(directory, localPath);
              entries.put({mode: 0o100644, timestamp,
                           contents: new Uint8Array([222, 173, 190, 239])}, file);
              transaction.oncomplete = () => { db.close(); resolve(); };
            } else {
              const read = entries.get(file);
              transaction.oncomplete = () => {
                db.close();
                resolve(read.result && Array.from(read.result.contents));
              };
            }
          };
        })""",
        [LEGACY_UI_MOUNT, profile, seed],
    )


def assert_layout(page, host):
    visible_ids = page.locator("#chat [data-apptraverse-control-id]").evaluate_all(
        """controls => controls.filter(element => !element.hidden)
                     .map(element => Number(element.dataset.apptraverseControlId))"""
    )
    common = [105, 106, 107, 108, 109, 110, 111, 112]
    assert sorted(visible_ids) == sorted(common + ([101, 102] if host else [103, 104]))
    expect(page.locator("#chat [data-apptraverse-desktop-window]")).to_have_count(1)
    expect(control(page, 110)).to_have_text("My Aether ID" if host else "Host Aether ID")
    expect(control(page, 102 if host else 104)).to_have_text("Copy" if host else "Join")
    expect(control(page, 108)).to_have_text("Send")
    expect(page.get_by_role("listbox", name="Participants")).to_have_count(1)
    expect(control(page, 106)).to_have_attribute("aria-label", "Messages")
    expect(control(page, 106)).to_have_js_property("readOnly", True)
    expect(control(page, 107)).to_have_attribute("aria-label", "Message")
    expect(control(page, 109)).to_have_attribute("role", "status")
    ids = [110, 111, 112, 105, 106, 107, 108, 109]
    boxes = {control_id: control(page, control_id).bounding_box() for control_id in ids}
    assert all(box and box["width"] > 0 and box["height"] > 0 for box in boxes.values())
    assert boxes[110]["y"] < boxes[111]["y"] == boxes[112]["y"]
    assert boxes[105]["x"] < boxes[106]["x"]
    assert boxes[106]["y"] < boxes[107]["y"] == boxes[108]["y"] < boxes[109]["y"]
    assert boxes[107]["x"] < boxes[108]["x"]


def peer_command(page, export, text):
    return page.evaluate(
        """([method, text]) => {
          const pointer = Module.stringToNewUTF8(text);
          try { return Module[method](pointer); }
          finally { Module._free(pointer); }
        }""",
        [export, text],
    )


def expect_peer_received(page, text):
    page.wait_for_function(
        """text => {
          const pointer = Module.stringToNewUTF8(text);
          try { return Module._SharedFixturePeerReceived(pointer); }
          finally { Module._free(pointer); }
        }""",
        arg=text,
        timeout=30_000,
    )


def assert_keyboard_reaches(page, control_ids):
    focused = set()
    for _ in range(12):
        page.keyboard.press("Tab")
        current = page.evaluate("document.activeElement.dataset.apptraverseControlId")
        if current:
            focused.add(int(current))
    assert control_ids <= focused, focused


def join_peer(page, host, paste=False):
    if host:
        expect(control(page, 108)).to_be_enabled(timeout=30_000)
    page.wait_for_function("Module._SharedFixturePreparePeer()", timeout=30_000)
    if not host:
        expect(control(page, 104)).to_be_enabled(timeout=30_000)
        invite = control(page, 103)
        if paste:
            invite.press_sequentially(PEER_UID[:4])
            expect(invite).to_have_value(PEER_UID[:4])
            invite.evaluate(
                "el => el.addEventListener('paste', "
                "e => { window.fixtureTrustedPaste = e.isTrusted; }, {once: true})"
            )
            page.evaluate("uid => navigator.clipboard.writeText(uid)", PEER_UID)
            invite.press("ControlOrMeta+A")
            invite.press("ControlOrMeta+V")
            assert page.evaluate("window.fixtureTrustedPaste") is True
        else:
            invite.press_sequentially(PEER_UID)
        expect(invite).to_have_value(PEER_UID)
        invite.press("Enter")
    try:
        expect(control(page, 108)).to_be_enabled(timeout=30_000)
    except AssertionError as error:
        status = control(page, 109).inner_text()
        raise AssertionError(f"Fixture join status: {status}") from error
    expect(control(page, 105)).to_contain_text(PEER, timeout=30_000)


def check_transcript_scroll(page):
    transcript = control(page, 106)
    for label in ("first", "second"):
        message = "\n".join(
            f"{label} {index:02d} Проверка 🌍 " + "wrapped text " * 6
            for index in range(22)
        )
        peer_command(page, "_SharedFixturePeerSend", message)
        expect(transcript).to_have_value(re.compile(f"{label} 21"), timeout=30_000)

    transcript.evaluate("el => { el.scrollTop = 250; }")
    page.wait_for_function("Module._SharedFixtureTranscriptOffset() > 0")
    expected_offset = page.evaluate("Module._SharedFixtureTranscriptOffset()")
    expected_top = transcript.evaluate("el => el.scrollTop")
    assert expected_top > 0

    peer_command(page, "_SharedFixturePeerSend", "late fixture message")
    expect(transcript).to_have_value(re.compile("late fixture message"))
    assert page.evaluate("Module._SharedFixtureTranscriptOffset()") == expected_offset
    assert abs(transcript.evaluate("el => el.scrollTop") - expected_top) <= 1

    # Remount during the same browser turn as both edits so the first is
    # unacknowledged and the latest text exists only in the native editor.
    old_control = transcript.element_handle()
    assert page.evaluate(
        """() => {
          const el = document.querySelector('[data-apptraverse-control-id="107"]');
          el.focus();
          for (const text of ['older draft', 'unsent before remount']) {
            el.value = text;
            el.dispatchEvent(new InputEvent('input', {bubbles: true}));
          }
          el.setSelectionRange(2, 5, 'forward');
          const edit = el.__apptraverseTextEdits;
          const pending = edit.inFlight && edit.dirty;
          Module._SharedFixtureRemount();
          return pending;
        }"""
    )
    assert old_control.evaluate("el => !el.isConnected")
    composer = control(page, 107)
    expect(composer).to_have_value("unsent before remount")
    expect(composer).to_be_focused()
    assert composer.evaluate(
        "el => el.selectionStart === 2 && el.selectionEnd === 5 "
        "&& el.selectionDirection === 'forward'"
    )
    expect(transcript).to_have_value(re.compile("late fixture message"))
    assert page.evaluate("Module._SharedFixtureTranscriptOffset()") == expected_offset
    page.wait_for_function(
        """top => Math.abs(document.querySelector('[data-apptraverse-control-id="106"]').scrollTop - top) <= 1""",
        arg=expected_top,
    )


def check_host(page, profile, evidence):
    wait_for_chat(page)
    assert not page.evaluate("mount => Module.FS.analyzePath(mount).exists", LEGACY_UI_MOUNT)
    assert_layout(page, host=True)
    expect(control(page, 101)).to_have_value(GUI_UID, timeout=30_000)
    expect(control(page, 108)).to_be_enabled(timeout=30_000)
    control(page, 102).focus()
    control(page, 102).press("Enter")
    expect(control(page, 109)).to_contain_text("Aether ID copied", timeout=10_000)
    assert page.evaluate("navigator.clipboard.readText()") == GUI_UID
    join_peer(page, host=True)
    assert_keyboard_reaches(page, {102, 105, 107, 108})

    composer = control(page, 107)
    transcript = control(page, 106)
    composer.press_sequentially("native-caret")
    expect(composer).to_have_value("native-caret")
    composer.press("Home")
    composer.press("ArrowRight")
    peer_command(page, "_SharedFixturePeerSend", "fixture reply Привет 🌍")
    expect(transcript).to_have_value(
        f"{PEER}: fixture reply Привет 🌍", timeout=30_000
    )
    assert composer.evaluate("(el) => document.activeElement === el && el.selectionStart === 1")
    composer.press("Enter")
    expect_peer_received(page, "native-caret")
    expect(composer).to_have_value("")
    expect(transcript).to_have_value(re.compile("native-caret"))
    assert transcript.input_value().count("native-caret") == 1

    composer.fill("rapid first")
    composer.press("Enter")
    composer.fill("rapid second")
    expect_peer_received(page, "rapid first")
    expect(composer).to_have_value("rapid second")
    composer.press("Enter")
    expect_peer_received(page, "rapid second")
    expect(composer).to_have_value("")

    composer.fill("superseded button draft")
    composer.fill("button message")
    control(page, 108).click()
    expect_peer_received(page, "button message")
    expect(composer).to_be_focused()
    check_transcript_scroll(page)
    composer.fill("unsent draft")
    expect(composer).to_have_value("unsent draft")

    window = page.locator("#chat [data-apptraverse-desktop-window]")
    viewport = page.locator("#chat")
    page.emulate_media(color_scheme="dark")
    expect(window).to_have_attribute("data-apptraverse-theme", "dark")
    assert window.evaluate("(el) => getComputedStyle(el).backgroundColor") != "rgb(255, 255, 255)"
    page.emulate_media(forced_colors="active")
    expect(window).to_have_attribute("data-apptraverse-theme", "system")
    expect(viewport).to_have_css("color-scheme", "light dark")
    page.emulate_media(forced_colors="none", color_scheme="light")
    expect(window).to_have_attribute("data-apptraverse-theme", "light")
    expect(viewport).to_have_css("color-scheme", "light")
    light_background = viewport.evaluate("el => getComputedStyle(el).backgroundColor")
    page.evaluate("Module._SharedFixtureSetDark()")
    expect(window).to_have_attribute("data-apptraverse-theme", "dark")
    expect(viewport).to_have_css("color-scheme", "dark")
    dark_background = viewport.evaluate("el => getComputedStyle(el).backgroundColor")
    assert dark_background != light_background
    expect(viewport).to_have_css(
        "background-color", window.evaluate("el => getComputedStyle(el).backgroundColor")
    )
    if evidence:
        page.screenshot(path=evidence / "web-host-dark.png")
        (evidence / "web-host-aria.txt").write_text(
            page.locator("#chat").aria_snapshot(), encoding="utf-8"
        )

    page.reload()
    wait_for_chat(page)
    expect(window).to_have_attribute("data-apptraverse-theme", "dark")
    expect(viewport).to_have_css("color-scheme", "dark")
    expect(viewport).to_have_css("background-color", dark_background)
    expect(composer).to_have_value("")
    expect(transcript).to_have_value("")
    assert page.evaluate(
        """([mount, profile]) =>
          Module.FS.analyzePath(mount + '/' + profile + '/local/user.bin').exists &&
          !Module.FS.analyzePath(mount + '/' + profile + '/user.bin').exists &&
          !Module.FS.analyzePath('/shared-network/' + profile + '/user.bin').exists""",
        [S0_UI_MOUNT, profile],
    )
    assert not page.evaluate("mount => Module.FS.analyzePath(mount).exists", LEGACY_UI_MOUNT)
    assert legacy_local_file(page, profile) == [222, 173, 190, 239]
    join_peer(page, host=True)
    composer.fill("after reload")
    composer.press("Enter")
    expect_peer_received(page, "after reload")


def check_client(page, evidence, paste=False):
    wait_for_chat(page)
    assert_layout(page, host=False)
    expect(control(page, 108)).to_be_disabled()
    join_peer(page, host=False, paste=paste)
    expect(control(page, 103)).to_have_js_property("readOnly", True)
    control(page, 107).fill("client reply")
    control(page, 107).press("Enter")
    expect_peer_received(page, "client reply")
    if evidence:
        page.screenshot(path=evidence / "web-client.png")
        (evidence / "web-client-aria.txt").write_text(
            page.locator("#chat").aria_snapshot(), encoding="utf-8"
        )
    page.set_viewport_size({"width": 360, "height": 480})
    page.wait_for_function("document.querySelector('#chat').scrollWidth > innerWidth")
    control(page, 108).scroll_into_view_if_needed()
    expect(control(page, 108)).to_be_in_viewport()


def check_russian(page):
    wait_for_chat(page)
    expect(page.locator("html")).to_have_attribute("lang", "ru")
    expect(page.get_by_role("listbox", name="Участники")).to_have_count(1)
    expect(control(page, 106)).to_have_attribute("aria-label", "Сообщения")
    expect(control(page, 107)).to_have_attribute("aria-label", "Сообщение")
    expect(control(page, 108)).to_have_text("Отправить")
    expect(control(page, 101)).to_have_value(GUI_UID, timeout=30_000)
    expect(control(page, 108)).to_be_enabled(timeout=30_000)
    page.evaluate("Object.defineProperty(navigator, 'clipboard', {value: undefined})")
    control(page, 102).click()
    expect(control(page, 109)).to_contain_text("Не удалось скопировать Aether ID")


def capture_portable_user(page, profile):
    assert page.evaluate("""() => {
      Module._SharedFixturePreferRussian();
      return Module._SharedSave();
    }""") == 1
    return page.evaluate(
        """([mount, profile]) =>
          Array.from(Module.FS.readFile(mount + '/' + profile + '/user.bin'))""",
        [S0_UI_MOUNT, profile],
    )


def check_portable_user_transfer(page, profile, user_bytes):
    window = page.locator("#chat [data-apptraverse-desktop-window]")
    page.emulate_media(color_scheme="light")
    expect(window).to_have_attribute("data-apptraverse-theme", "light")
    assert page.evaluate("Module._SharedSave()") == 1
    assert page.evaluate(
        """async ([mount, profile, userBytes]) => {
          const fs = Module.FS;
          const base = mount + '/' + profile;
          const userFile = base + '/user.bin';
          const localFile = base + '/local/user.bin';
          const before = fs.readFile(localFile);
          if (fs.analyzePath(userFile).exists) return false;
          fs.writeFile(userFile, new Uint8Array(userBytes));
          await new Promise((resolve, reject) =>
            fs.syncfs(false, error => error ? reject(error) : resolve()));
          const after = fs.readFile(localFile);
          return before.length === after.length && before.every((byte, i) => byte === after[i]);
        }""",
        [S0_UI_MOUNT, profile, user_bytes],
    )
    page.reload()
    wait_for_chat(page)
    expect(page.locator("html")).to_have_attribute("lang", "ru")
    expect(control(page, 108)).to_have_text("Отправить")
    expect(window).to_have_attribute("data-apptraverse-theme", "light")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--url", required=True)
    parser.add_argument("--evidence-dir", type=Path)
    args = parser.parse_args()
    origin = urlsplit(args.url)
    if origin.scheme != "http" or origin.hostname not in LOOPBACK_HOSTS:
        parser.error("Use an HTTP loopback URL for the local WebAssembly fixture")
    if args.evidence_dir:
        args.evidence_dir.mkdir(parents=True, exist_ok=True)
    stamp = str(time.time_ns())
    errors = []
    external = []

    def route_request(route):
        if urlsplit(route.request.url.removeprefix("blob:")).hostname in LOOPBACK_HOSTS:
            route.continue_()
        else:
            external.append(route.request.url)
            route.abort()

    def route_socket(socket):
        external.append(socket.url)
        socket.close()

    def watch_console(message):
        if message.type == "error" and (
            "profile checkpoint" in message.text or "IDBFS lifecycle" in message.text
        ):
            errors.append(message.text)

    with sync_playwright() as playwright:
        browser = playwright.chromium.launch(channel="chrome", headless=True)
        print(f"Chrome {browser.version}", flush=True)

        def configure_context(context):
            context.route("**/*", route_request)
            context.route_web_socket("**/*", route_socket)

        def open_fixture(context, role, case=""):
            page = context.new_page()
            page.on("pageerror", lambda error: errors.append(str(error)))
            page.on("console", watch_console)
            profile = f"{role}{case}{stamp}"
            query = urlencode({"role": role, "profile": profile, "loadOnly": "1"})
            page.goto(f"{args.url}?{query}", timeout=120_000)
            return page, profile

        with browser.new_context(
            viewport={"width": 1000, "height": 720},
            locale="en-US",
            permissions=["clipboard-read", "clipboard-write"],
        ) as context:
            configure_context(context)
            seed_url = urljoin(args.url, "/_shared_chat_legacy_seed")
            context.route(seed_url, lambda route: route.fulfill(
                content_type="text/html", body="<!doctype html>"
            ))
            seed_page = context.new_page()
            seed_page.goto(seed_url)
            legacy_local_file(seed_page, f"host{stamp}", seed=True)
            seed_page.close()
            page, profile = open_fixture(context, "host")
            check_host(page, profile, args.evidence_dir)
            user_bytes = capture_portable_user(page, profile)
            assert user_bytes
            page.close()
            for case in ("typing", "paste"):
                page, profile = open_fixture(context, "client", case)
                check_client(page, args.evidence_dir if case == "typing" else None,
                             paste=case == "paste")
                if case == "typing":
                    check_portable_user_transfer(page, profile, user_bytes)
                page.close()
        with browser.new_context(locale="ru-RU") as context:
            configure_context(context)
            page, _ = open_fixture(context, "host")
            check_russian(page)
            page.close()
        browser.close()
    assert not external, external
    assert not errors, errors
    print("PASS Chrome/WASM local join and exchange, native controls, keyboard, "
          "full ID typing, native paste, caret, draft remount, localization, "
          "theme changes, transcript remount, "
          "viewport scrolling, S0 LOCAL reload, portable USER transfer and legacy isolation")


if __name__ == "__main__":
    main()
