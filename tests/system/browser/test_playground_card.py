"""The card of a lesson, seen in a browser (DS-903, DS-910, REQ-00831-1).

The playground's built site (playground/site, made by playground/build.py over the engine for a page) is served as
files and opened in a headless Chromium, as a reader opens it. Each test opens a lesson at a window size, steps through
it with the card's own buttons ("Got it", "Write it for me") up to one step, and measures where the card stands, the
pet that looks over its edge counted: the five places the page chooses for it, each where a reader meets it.

The site is PLAYGROUND_SITE, else playground/site; the browser is PLAYWRIGHT_CHROME, else Playwright's own.
"""

from __future__ import annotations

import http.server
import os
import pathlib
import threading

import pytest

__verifies__ = ("SVER-00037-1",)

playwright = pytest.importorskip("playwright.sync_api")

ROOT = pathlib.Path(__file__).resolve().parents[3]
SITE = pathlib.Path(os.environ.get("PLAYGROUND_SITE", ROOT / "playground" / "site"))
PET_ROOM = 34  # what looks over the card's top edge, as the page's PET_ROOM
RECT = "e => { const r = e.getBoundingClientRect(); return [r.left, r.top, r.right, r.bottom]; }"
SEEN = f"""() => {{
  const r = {RECT}, card = document.querySelector('.coach'), line = document.querySelector('.coach-line');
  const pane = document.querySelector('.pane.coached');
  const text = [...document.querySelectorAll('.CodeMirror-line > span')].map(r).filter(t => t[2] > t[0]);
  return {{card: r(card), line: line ? r(line) : null, pane: pane ? r(pane) : null, editor: r(document.getElementById('left')), text}};
}}"""


def _overlap(a: list[float], b: list[float]) -> bool:
    return a[0] < b[2] and b[0] < a[2] and a[1] < b[3] and b[1] < a[3]


def _inside(a: list[float], box: list[float]) -> bool:
    return box[0] <= a[0] and a[2] <= box[2] and box[1] <= a[1] and a[3] <= box[3]


class _Quiet(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs) -> None:
        super().__init__(*args, directory=str(SITE), **kwargs)

    def log_message(self, *args) -> None:  # the requests are not the test's output
        pass


@pytest.fixture(scope="module")
def site_url():
    if not (SITE / "index.html").exists():
        pytest.fail(
            f"no built site at {SITE}: python3 playground/build.py --wasm <build-wasm> --out {SITE}"
        )
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), _Quiet)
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


@pytest.fixture
def seen(site_url, browser):
    """Where things stand at one step of a lesson, at a window size: the card with its pet, the line it points at (the
    whole highlighted band), the drawing it points at, the editor and the text of each line."""
    pages = []

    def at(lesson: str, size: tuple[int, int], step: int) -> dict:
        page = browser.new_page(viewport={"width": size[0], "height": size[1]})
        pages.append(page)
        errors: list[str] = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.goto(
            f"{site_url}?example={lesson}&lang=en",
            wait_until="domcontentloaded",
            timeout=60000,
        )
        for k in range(step + 1):
            page.wait_for_selector(f".coach[data-step='{k}']", timeout=60000)
            if k < step:
                page.click(".coach .c-ack, .coach .c-for-me")
        page.wait_for_function("document.fonts.status === 'loaded'", timeout=60000)
        page.wait_for_timeout(
            700
        )  # the card is placed again on the next frames, once the fonts are in
        out = page.evaluate(SEEN)
        assert errors == []
        out["card"][1] -= PET_ROOM
        return out

    yield at
    for page in pages:
        page.close()


class TestPlaygroundCard:
    def test_stands_beside_the_text_when_there_is_room(self, seen) -> None:
        s = seen("01-a-class", (2560, 1440), 2)
        widest = max(t[2] for t in s["text"])
        assert s["line"] and s["card"][0] >= widest + 20, (s["card"], widest)
        assert [t for t in s["text"] if _overlap(s["card"], t)] == [], s[
            "card"
        ]  # the line's own text among them
        assert _inside(s["card"], s["editor"]), (s["card"], s["editor"])

    def test_stands_below_a_short_file_with_no_room_beside_it_on_none_of_its_lines(
        self, seen
    ) -> None:
        s = seen("01-a-class", (1440, 900), 2)
        last = max(t[3] for t in s["text"])
        assert s["line"] and s["card"][1] >= last, (s["card"], last)
        assert not _overlap(s["card"], s["line"]), (s["card"], s["line"])
        assert [t for t in s["text"] if _overlap(s["card"], t)] == [], s["card"]
        assert _inside(s["card"], s["editor"]), (s["card"], s["editor"])

    def test_for_a_drawing_stands_below_the_drawings_and_off_the_code(
        self, seen
    ) -> None:
        s = seen("01-a-class", (1440, 900), 3)
        assert s["pane"] and s["card"][1] >= s["pane"][3], (s["card"], s["pane"])
        assert s["card"][0] >= s["editor"][2], (s["card"], s["editor"])

    def test_for_a_drawing_with_no_room_below_stands_beside_it(self, seen) -> None:
        s = seen("01-a-class", (1280, 600), 3)
        assert s["pane"] and s["card"][2] <= s["pane"][0], (s["card"], s["pane"])
        assert not _overlap(s["card"], s["pane"]), (s["card"], s["pane"])

    def test_in_a_long_file_stands_off_the_line_it_points_at(self, seen) -> None:
        s = seen("02-members", (1280, 600), 8)
        assert (
            max(t[3] for t in s["text"]) > s["editor"][3]
        ), "the file is longer than the editor"
        assert s["line"] and not _overlap(s["card"], s["line"]), (s["card"], s["line"])
