"""The site and every page DriftSpec writes ask nothing of other servers (DS-514).

A visitor's browser sends its IP address to every host a page fetches from, so the playground's site serves its fonts
and libraries itself, and the pages ds writes (the viewer of a design, the live viewer's shell) use the reader's own
fonts and fetch nothing. The test reads what each page would fetch, every resource reference in its HTML, its CSS and
its scripts (a script, a stylesheet, a font, an image, an import, a fetch, a WebAssembly module), and records every
one that names a host; it expects none. A link a reader clicks (an anchor, mailto:) is no request, nor is an XML
namespace, which names and fetches nothing.
"""

from __future__ import annotations

import pathlib
import re

import pytest

__verifies__ = ("SVER-00033-1",)

ROOT = pathlib.Path(__file__).resolve().parents[3]
SITE = ROOT / "playground" / "web"

# a reference that fetches, wherever a page writes it: an element's src, a link's href (stylesheet, icon, preconnect,
# preload), poster and srcset; url() and @import in CSS; import, fetch, new URL, Worker and importScripts in scripts
FETCHES = [
    re.compile(
        r"""<(?:script|img|iframe|source|video|audio|embed|track|input)\b[^>]*?\b(?:src|poster|srcset)\s*=\s*["']([^"']+)""",
        re.I,
    ),
    re.compile(r"""<link\b[^>]*?\bhref\s*=\s*["']([^"']+)""", re.I),
    re.compile(r"""url\(\s*["']?([^"')\s]+)""", re.I),
    re.compile(r"""@import\s+(?:url\()?\s*["']([^"']+)""", re.I),
    re.compile(r"""\bimport\s*\(\s*["'`]([^"'`]+)"""),
    re.compile(r"""\bimport\b[^;"'`]*?\bfrom\s*["']([^"']+)"""),
    re.compile(r"""\bfetch\s*\(\s*["'`]([^"'`]+)"""),
    re.compile(r"""\bnew\s+URL\s*\(\s*["'`]([^"'`]+)"""),
    re.compile(r"""\b(?:Worker|SharedWorker|importScripts)\s*\(\s*["'`]([^"'`]+)"""),
    re.compile(r"""\.(?:src|href)\s*=\s*["'`]([^"'`]+)"""),
]
# what is no request: a namespace names a vocabulary and fetches nothing
NAMESPACES = re.compile(r"^https?://www\.w3\.org/")


def remote(reference: str) -> bool:
    """Whether a reference names a host: absolute (http, https, ws) or protocol-relative (//host)."""
    return bool(
        re.match(r"^(?:[a-z][a-z0-9+.-]*:)?//", reference.strip(), re.I)
    ) and not NAMESPACES.match(reference)


def requests_to_other_hosts(text: str) -> list[str]:
    """Every reference in a page's text that would fetch from another host."""
    out = []
    for pattern in FETCHES:
        out += [m.group(1) for m in pattern.finditer(text) if remote(m.group(1))]
    return sorted(set(out))


def site_files() -> list[pathlib.Path]:
    """What the site's pages are made of: its HTML, CSS and scripts, the vendored libraries included."""
    return sorted(
        p
        for p in SITE.rglob("*")
        if p.suffix in {".html", ".css", ".js", ".mjs"} and p.is_file()
    )


class TestNoOtherHosts:
    def test_the_site_fetches_nothing_from_other_hosts(self):
        files = site_files()
        assert any(f.name == "index.html" for f in files)
        found = {
            str(f.relative_to(ROOT)): requests_to_other_hosts(
                f.read_text(encoding="utf-8")
            )
            for f in files
        }
        assert {f: r for f, r in found.items() if r} == {}

    def test_the_site_serves_its_fonts_and_libraries_with_their_licences(self):
        page = (SITE / "index.html").read_text(encoding="utf-8")
        for served in (
            "fonts/figtree-latin.woff2",
            "fonts/jetbrains-mono-latin.woff2",
            "vendor/codemirror-5.65.16/codemirror.js",
            "vendor/marked-12.0.2/marked.esm.js",
        ):
            assert served in page
            assert (SITE / served).is_file()
        assert "vendor/web-tree-sitter-0.26.13/" in (SITE / "highlight.js").read_text(
            encoding="utf-8"
        )
        for licence in (
            "fonts/OFL-Figtree.txt",
            "fonts/OFL-JetBrainsMono.txt",
            "vendor/codemirror-5.65.16/LICENSE",
            "vendor/marked-12.0.2/LICENSE.md",
            "vendor/web-tree-sitter-0.26.13/LICENSE",
        ):
            assert (SITE / licence).is_file(), licence

    @pytest.mark.verifies("SVER-00034-2")
    def test_every_tab_carries_the_legal_notice_and_the_privacy_note_in_both_languages(
        self,
    ):
        page = (SITE / "index.html").read_text(encoding="utf-8")
        assert re.search(
            r'<footer id="sitefoot">© 2026 ARGOSQA SLU · <a data-tab="legal"[^>]*></a> · <a data-tab="privacy"',
            page,
        )
        for section in ("legal", "privacy"):
            block = re.search(
                rf'<section class="page" id="{section}".*?</section>', page, re.S
            ).group(0)
            assert '<div lang="en">' in block and '<div lang="es">' in block
        assert "B88889589" in page and "OR-19455" in page and "AEPD" in page

    def test_a_viewer_ds_writes_fetches_nothing(self):
        driftspec = pytest.importorskip("driftspec")
        page = driftspec.page(
            {
                "shop.ds": "package shop {\n  module store {\n    class Cart { + total() -> int }\n  }\n}\n"
            },
            "shop",
        )
        assert page.lstrip().lower().startswith("<!doctype html")
        assert requests_to_other_hosts(page) == []

    def test_the_live_viewers_shell_fetches_nothing(self):
        live_page = pytest.importorskip("drift_core.live.live_page")
        assert requests_to_other_hosts(live_page.shell("shop", "/tmp/shop")) == []

    def test_a_page_that_asks_another_host_is_told(self):
        # the patterns find what this change removed, so a font or a library fetched from a CDN again fails the test
        removed = """<link href="https://fonts.googleapis.com/css2?family=Figtree" rel="stylesheet">
<script src="https://cdnjs.cloudflare.com/ajax/libs/codemirror/5.65.16/codemirror.min.js"></script>
<script>const RUNTIME = "x"; await import("https://cdn.jsdelivr.net/npm/marked@12.0.2/lib/marked.esm.js");
l.href='https://fonts.googleapis.com/css2?family=JetBrains+Mono'; new URL("//cdn.example.org/a.wasm");</script>
<style>@font-face { src: url(https://fonts.gstatic.com/s/figtree.woff2) }</style>
<a href="https://github.com/derivasoftware/driftspec">GitHub</a><svg xmlns="http://www.w3.org/2000/svg"></svg>"""
        assert requests_to_other_hosts(removed) == [
            "//cdn.example.org/a.wasm",
            "https://cdn.jsdelivr.net/npm/marked@12.0.2/lib/marked.esm.js",
            "https://cdnjs.cloudflare.com/ajax/libs/codemirror/5.65.16/codemirror.min.js",
            "https://fonts.googleapis.com/css2?family=Figtree",
            "https://fonts.googleapis.com/css2?family=JetBrains+Mono",
            "https://fonts.gstatic.com/s/figtree.woff2",
        ]
