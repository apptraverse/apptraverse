#!/usr/bin/env python3
"""Native Chromium WindowCatalog LOCAL scroll: reload, USER import, cold phase."""
from __future__ import annotations
import argparse
import json
from pathlib import Path
from urllib.parse import urlencode, urlsplit, urlunsplit
from playwright.sync_api import expect, sync_playwright
from wasm_window_catalog_browser_smoke import ACTIVE, MAIN, ROWS, child_page, control, load, main_page, shutdown, snapshot

LIST = MAIN + ' .apptraverse-list'
ANCHOR = """() => {
  const list = document.querySelector('.catalog-page-main .apptraverse-list');
  const top = list.getBoundingClientRect().top + list.clientTop;
  const row = [...list.children].find(row => row.getBoundingClientRect().bottom > top);
  if (!row) return {row: 0, offset: 0, top: list.scrollTop};
  return {row: Number(row.dataset.rowId),
    offset: Math.max(0, Math.round(top - row.getBoundingClientRect().top)),
    top: list.scrollTop};
}"""


def ready(page):
    expect(page.locator(ACTIVE)).to_have_count(1, timeout=60000)
    main_page(page)
    page.wait_for_function("() => document.querySelector('.catalog-page-main .apptraverse-list').clientHeight > 0")


def settle(page):
    page.evaluate("() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve)))")


def expect_anchor(page, wanted):
    page.wait_for_function("expected => { const actual = (" + ANCHOR + ")(); return actual.row === expected.row && Math.abs(actual.offset - expected.offset) <= 1; }", arg=wanted)
    settle(page)
    actual = page.evaluate(ANCHOR)
    assert actual['row'] == wanted['row'] and abs(actual['offset'] - wanted['offset']) <= 1, (wanted, actual)


def reload(page):
    page.reload(wait_until='domcontentloaded')
    ready(page)


def bytes_at(page, path):
    return page.evaluate("path => Array.from(Module.FS.readFile(path))", path)


def saved_files(page):
    files = snapshot(page)
    assert len(files) == 2 and all(item['size'] > 0 for item in files), files
    user = next(item for item in files if '/local/' not in item['path'])
    local = next(item for item in files if '/local/' in item['path'])
    return user, local


def import_user(page, path, data, url):
    # Stop the model at its actual app-close boundary, then copy exactly USER.
    # The destination LOCAL is never copied, reset, or decoded by this fixture.
    shutdown(page)
    _, before = saved_files(page)
    page.evaluate("""async ({path, bytes}) => {
      Module.FS.writeFile(path, new Uint8Array(bytes));
      await new Promise((resolve, reject) => Module.FS.syncfs(false,
        error => error ? reject(String(error)) : resolve()));
    }""", {'path': path, 'bytes': data})
    _, after = saved_files(page)
    assert after['sha'] == before['sha'], 'USER transfer changed LOCAL bytes'
    load(page, url)
    ready(page)
    return before


def seed(page, url, artifacts):
    load(page, url)
    ready(page)
    expect(page.locator(ROWS)).to_have_count(0)
    for number in range(1, 41):
        main_page(page)
        control(page, 5002).click()
        expect(page.locator(ROWS)).to_have_count(number, timeout=15000)
        child_page(page, f'Window {number}')
        # Population is setup, not a many-open-window performance benchmark.
        page.locator(ACTIVE + ' button').click()
        ready(page)
        expect(page.locator(ROWS).nth(number - 1)).to_have_text(f'Window {number} (Closed)')
        if number == 2:
            main_page(page)
            reload(page)
            user_file, _ = saved_files(page)
            prefix_user = bytes_at(page, user_file['path'])
    main_page(page)
    # Deliberately keep selection separate from the scroll referent.
    page.locator(ROWS).nth(1).click()
    expect(page.locator(ROWS).nth(1)).to_have_attribute('aria-selected', 'true')
    box = page.locator(LIST).bounding_box()
    assert box and box['height'] > 0
    row_height = page.locator(ROWS).first.evaluate('row => row.getBoundingClientRect().height')
    page.mouse.move(box['x'] + box['width'] / 2, box['y'] + box['height'] / 2)
    page.mouse.wheel(0, row_height * 16 + 7)
    page.wait_for_function("() => document.querySelector('.catalog-page-main .apptraverse-list').scrollTop > 100")
    page.wait_for_timeout(250)
    anchor = page.evaluate(ANCHOR)
    assert anchor['row'] > 0 and anchor['offset'] > 0, anchor
    reload(page)
    expect_anchor(page, anchor)
    first_user, first_local = saved_files(page)
    print('PASS: native wheel anchor restored after reload', anchor, flush=True)

    # A second native wheel edit is purely LOCAL; native USER bytes stay exact.
    box = page.locator(LIST).bounding_box()
    page.mouse.move(box['x'] + box['width'] / 2, box['y'] + box['height'] / 2)
    page.mouse.wheel(0, row_height * 3 + 5)
    page.wait_for_timeout(250)
    anchor = page.evaluate(ANCHOR)
    reload(page)
    expect_anchor(page, anchor)
    second_user, second_local = saved_files(page)
    assert second_user['sha'] == first_user['sha'], 'native scroll changed USER'
    assert second_local['sha'] != first_local['sha'], 'native scroll was not saved in LOCAL'
    full_user = bytes_at(page, second_user['path'])
    print('PASS: scroll-only checkpoint changed LOCAL and preserved USER bytes', flush=True)

    # Temporarily import USER lacking the referent, then restore the full USER.
    retained = import_user(page, second_user['path'], prefix_user, url)
    expect(page.locator(ROWS)).to_have_count(2)
    settle(page)
    expect(page.locator(LIST)).to_have_js_property('scrollTop', 0)
    page.reload(wait_until='domcontentloaded')
    ready(page)
    _, absent_local = saved_files(page)
    assert absent_local['sha'] == retained['sha'], 'automatic missing-row fallback rewrote LOCAL'
    import_user(page, second_user['path'], full_user, url)
    expect(page.locator(ROWS)).to_have_count(40)
    expect_anchor(page, anchor)
    print('PASS: missing USER row displayed top without replacing LOCAL anchor; reimport restored referent', flush=True)
    reload(page)
    expect_anchor(page, anchor)
    page.screenshot(path=str(artifacts / 'scroll-restored.png'), full_page=True)
    (artifacts / 'scroll-manifest.json').write_text(json.dumps({'url': url, 'anchor': anchor, 'rows': 40}, indent=2))


def verify(page, url, artifacts):
    saved = json.loads((artifacts / 'scroll-manifest.json').read_text())
    load(page, url)
    ready(page)
    expect(page.locator(ROWS)).to_have_count(saved['rows'])
    expect_anchor(page, saved['anchor'])
    print('PASS: cold Chromium process restored LOCAL list anchor', saved['anchor'], flush=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--url', required=True)
    parser.add_argument('--cdp', required=True)
    parser.add_argument('--artifacts', required=True)
    parser.add_argument('--phase', choices=['seed', 'verify'], required=True)
    args = parser.parse_args()
    artifacts = Path(args.artifacts)
    artifacts.mkdir(parents=True, exist_ok=True)
    parts = urlsplit(args.url)
    url = urlunsplit((parts.scheme, parts.netloc, parts.path,
                     urlencode({'state-dir': '/persistent/scroll-user'}), parts.fragment))
    with sync_playwright() as playwright:
        browser = playwright.chromium.connect_over_cdp(args.cdp, no_defaults=True)
        context = browser.contexts[0]
        page = context.new_page()
        page.set_viewport_size({'width': 430, 'height': 420})
        errors = []
        page.on('pageerror', lambda error: errors.append(str(error)))
        try:
            (seed if args.phase == 'seed' else verify)(page, url, artifacts)
            assert not errors, errors
        finally:
            page.close(run_before_unload=True)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
