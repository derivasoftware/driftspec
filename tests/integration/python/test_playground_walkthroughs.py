"""The playground plays walkthroughs (REQ-00347-1, DS-696): the engine for a page in a browser (libds_browser beside the
Python face) answers a workspace's walkthroughs beside its diagrams, and the page plays them with the viewer's player."""

from __future__ import annotations

import importlib.util
import os
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[3]
LESSONS = ROOT / "playground" / "lessons"


def _replay():
    os.environ.setdefault("DS_BROWSER_LIB", str(ROOT / "build-py" / "libds_browser.so"))
    spec = importlib.util.spec_from_file_location("replay", LESSONS / "replay.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class TestPlaygroundWalkthroughs:
    def test_every_examples_walkthrough_plays_over_diagrams_the_page_draws(
        self,
    ) -> None:
        # the playground plays walkthroughs (REQ-00347-1, DS-696): the engine answers them beside the diagrams, and
        # each step shows one the page draws, so the player has its drawing; the shop's WALK_Buy among them
        replay = _replay()
        spec = importlib.util.spec_from_file_location(
            "build", ROOT / "playground" / "build.py"
        )
        build = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(build)
        played = set()
        for example in build.showcases():
            out = replay.engine(example["files"])
            drawn = {
                d["id"]
                for d in out["diagrams"]
                if d["kind"] != "walkthrough" and d.get("svg")
            }
            for walk in out["walkthroughs"]:
                played.add(walk["name"])
                assert walk["steps"], (example["id"], walk["name"])
                for step in walk["steps"]:
                    assert step["diagram"] in drawn, (
                        example["id"],
                        walk["name"],
                        step["title"],
                    )
        assert "WALK_Buy" in played

    def test_the_page_plays_walkthroughs_with_the_viewers_player(self) -> None:
        # one player for both pages (DS-696): the playground loads the viewer's and its build ships it
        page = (ROOT / "playground" / "web" / "index.html").read_text()
        assert '<script src="walkplayer.js"></script>' in page and "walkPlayer(" in page
        assert '"walkplayer.js"' in (ROOT / "playground" / "build.py").read_text()
