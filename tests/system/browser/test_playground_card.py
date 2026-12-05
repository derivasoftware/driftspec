"""The card of a lesson, seen in a browser (DS-903, REQ-00831-1).

The playground's built site (playground/site, made by playground/build.py over the engine for a page) is served as
files and opened in a headless Chromium at a desktop size, as a reader opens it. The first lesson's first step points
at a line of the code: its card, with the pet that looks over its edge, stands off that line, off every line of
text, and inside the editor. The vitest tests run the page's placing code alone; this runs the page.

The site is PLAYGROUND_SITE, else playground/site; the browser is PLAYWRIGHT_CHROME, else Playwright's own.
"""

from __future__ import annotations

import functools
import http.server
import os
import pathlib
import threading

import pytest

playwright = pytest.importorskip("playwright.sync_api")

ROOT = pathlib.Path(__file__).resolve().parents[3]
SITE = pathlib.Path(os.environ.get("PLAYGROUND_SITE", ROOT / "playground" / "site"))
PET_ROOM = 34  # what looks over the card's top edge, as the page's PET_ROOM
RECT = "e => { const r = e.getBoundingClientRect(); return [r.left, r.top, r.right, r.bottom]; }"


def _overlap(a: list[float], b: list[float]) -> bool:
    return a[0] < b[2] and b[0] < a[2] and a[1] < b[3] and b[1] < a[3]


@pytest.fixture(scope="module")
def site_url():
    if not (SITE / "index.html").exists():
        pytest.fail(f"no built site at {SITE}: python3 playground/build.py --wasm <build-wasm> --out {SITE}")
    handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=str(SITE))
    handler.log_message = lambda *args: None
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    yield f"http://127.0.0.1:{server.server_port}/"
    server.shutdown()


@pytest.fixture(scope="module")
def browser():
    with playwright.sync_playwright() as p:
        chrome = os.environ.get("PLAYWRIGHT_CHROME")
        b = p.chromium.launch(executable_path=chrome) if chrome else p.chromium.launch()
        yield b
        b.close()


class TestPlaygroundCard:
    @pytest.mark.parametrize("size", [(1440, 900), (1280, 800)])
    def test_the_card_of_a_lesson_stands_off_the_line_it_points_at_and_off_the_code(self, site_url, browser, size) -> None:
        page = browser.new_page(viewport={"width": size[0], "height": size[1]})
        errors: list[str] = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.goto(site_url + "?example=01-a-class&lang=en", wait_until="domcontentloaded", timeout=60000)
        page.wait_for_selector(".coach-line", timeout=60000)
        page.wait_for_selector(".coach", timeout=60000)
        page.wait_for_function("document.fonts.status === 'loaded'", timeout=60000)
        page.wait_for_timeout(500)  # the card is placed again on the next frames, once the fonts are in
        line = page.eval_on_selector(".coach-line", RECT)
        card = page.eval_on_selector(".coach", RECT)
        card[1] -= PET_ROOM
        editor = page.eval_on_selector("#left", RECT)
        text = page.eval_on_selector_all(".CodeMirror-line > span", f"els => els.map({RECT})")
        page.close()
        assert errors == []
        assert not _overlap(card, line), (card, line)
        assert [t for t in text if t[2] > t[0] and _overlap(card, t)] == [], card
        assert editor[0] <= card[0] and card[2] <= editor[2] and editor[1] <= card[1] and card[3] <= editor[3], (card, editor)
