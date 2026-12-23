"""driftspec.live, light or dark (REQ-00871-1, DS-893): the live page has a switch; it opens as the system is, keeps
the reader's choice where the viewer keeps its own, and the viewer inside it, with its drawings, follows the page."""

import re
import subprocess

from drift_core.live.live_page import shell

__verifies__ = ("VER-00872-1",)


def _line(page: str, start: str) -> str:
    at = page.index(start)
    return page[at : page.index("\n", at)]


class TestLightOrDark:
    def test_the_page_opens_as_the_system_is_unless_the_reader_chose(self):
        # the page's own code, run by node: the reader's choice wins, else the system's
        page = shell("t", "/w")
        script = (
            _line(page, "function themeOf(")
            + """
console.log([themeOf(null,false), themeOf(null,true), themeOf('dark',false), themeOf('light',true), themeOf('blue',true)].join(','));"""
        )
        out = subprocess.run(
            ["node", "-e", script], capture_output=True, text=True, check=True
        ).stdout.strip()
        assert out == "light,dark,dark,light,dark"

    def test_the_switch_keeps_the_choice_where_the_viewer_keeps_its_own(self):
        page = shell("t", "/w")
        assert re.search(r'<button id="mode"[^>]*>', page)
        assert (
            "const THEME_KEY='ds-viewer-theme'" in page
        )  # the viewer reads the same key (ViewerPage)
        assert "localStorage.setItem(THEME_KEY,t)" in _line(page, "$('mode').onclick=")
        assert (
            "addEventListener('storage'" in page
        )  # a choice made in another tab moves the page too

    def test_the_pages_switch_is_the_one_switch(self):
        # the viewer's own ◐ leaves its toolbar once it loads in the page; the page's own code, run by node
        page = shell("t", "/w")
        script = (
            _line(page, "function oneSwitch(")
            + """
let gone=0; const d={getElementById:id=>id==='mode'?{remove(){gone++;}}:null};
oneSwitch(d); oneSwitch({getElementById:()=>null}); oneSwitch(null); console.log(gone);"""
        )
        out = subprocess.run(
            ["node", "-e", script], capture_output=True, text=True, check=True
        ).stdout.strip()
        assert out == "1"
        assert "oneSwitch(f.contentDocument);" in page

    def test_the_viewer_opens_in_the_pages_theme(self):
        # written into the viewer's page before it loads, as a page written light opens light (REQ-00333-1)
        page = shell("t", "/w")
        start = page.index("f.srcdoc=html.replace(") + len("f.srcdoc=html.replace(")
        replace = page[start : page.index(");", start)]
        script = f"""const document={{documentElement:{{dataset:{{theme:'light'}}}}}}; const html='<!doctype html><html lang="en"><head>';
console.log(html.replace({replace}));"""
        out = subprocess.run(
            ["node", "-e", script], capture_output=True, text=True, check=True
        ).stdout.strip()
        assert out == '<!doctype html><html data-theme="light" lang="en"><head>'

    def test_a_chosen_theme_colours_the_page_whatever_the_system(self):
        page = shell("t", "/w")
        assert ':root[data-theme="dark"]{--bg:' in page
        assert (
            '@media (prefers-color-scheme:dark){:root:not([data-theme="light"]){'
            in page
        )
