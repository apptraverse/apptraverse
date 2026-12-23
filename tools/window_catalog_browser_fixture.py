#!/usr/bin/env python3
"""Shared helpers for active WindowCatalog browser checks."""

import re
from playwright.sync_api import Page, expect

MAIN = ".catalog-page-main"
ROWS = MAIN + " .apptraverse-list-row"
ACTIVE = ".catalog-page.page-active"


def control(page: Page, control_id: int):
    return page.locator(f'{MAIN} button[data-apptraverse-control-id="{control_id}"]')


def main_page(page: Page) -> None:
    if not page.locator(MAIN).evaluate("el => el.classList.contains('page-active')"):
        page.locator('#page-dots button').first.click()
    expect(page.locator(MAIN)).to_have_class(re.compile(r".*page-active.*"))


def child_page(page: Page, title: str = "Window 1") -> None:
    expect(page.locator('#page-title')).to_have_text(title)
    expect(page.locator(ACTIVE + ':not(.catalog-page-main)')).to_have_count(1)
    assert page.locator(ACTIVE).evaluate("el => Number(el.dataset.windowId) > 0"), 'ObjId became signed across Wasm/JS'


def snapshot(page: Page):
    return page.evaluate("""async () => {
      const fs = Module.FS;
      const result = [];
      async function walk(path) {
        if (!fs.analyzePath(path).exists) return;
        for (const name of fs.readdir(path)) {
          if (name === '.' || name === '..') continue;
          const child = path + '/' + name, stat = fs.stat(child);
          if (fs.isDir(stat.mode)) await walk(child);
          else {
            const bytes = fs.readFile(child);
            const digest = await crypto.subtle.digest('SHA-256', bytes);
            result.push({path: child, size: bytes.length, mtime: +stat.mtime,
              sha: Array.from(new Uint8Array(digest), b => b.toString(16).padStart(2, '0')).join('')});
          }
        }
      }
      await walk('/persistent');
      return result.sort((a,b) => a.path.localeCompare(b.path));
    }""")


def load(page: Page, url: str) -> None:
    page.goto(url, wait_until='domcontentloaded', timeout=60000)
    expect(page.locator(ACTIVE)).to_have_count(1, timeout=60000)
    expect(control(page, 5002)).to_have_count(1)
    expect(control(page, 5005)).to_have_count(0)
    # Restored fullscreen deliberately removes ordinary menus from the
    # accessibility tree while retaining their authored DOM for normal mode.
    expect(page.locator('#application-menu select')).to_have_count(2)
    assert page.evaluate("crossOriginIsolated && typeof SharedArrayBuffer !== 'undefined'")


def shutdown(page: Page):
    page.locator('#shutdown-button').click()
    expect(page.locator('#status')).to_have_text(re.compile(r'^(Stopped|Приложение остановлено)$'), timeout=60000)
    files = snapshot(page)
    assert files and all(f['path'].endswith('/user.bin') and f['size'] > 0 for f in files), files
    assert len({f['path'].rsplit('/', 1)[0] for f in files}) == len(files), files
    assert page.locator('.catalog-page').count() == 0
    for menu in page.locator('#application-menu select').all():
        expect(menu).to_be_disabled()
    return files
