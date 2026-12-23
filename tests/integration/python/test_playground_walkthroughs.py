"""The playground plays walkthroughs (REQ-00347-2, DS-696): the engine for a page in a browser (libds_browser beside the
Python face) answers a workspace's walkthroughs beside its diagrams, and the page plays them with the viewer's player."""

from __future__ import annotations

import importlib.util
import os
import pathlib

__verifies__ = ("VER-00408-2",)

ROOT = pathlib.Path(__file__).resolve().parents[3]
LESSONS = ROOT / "playground" / "lessons"


def _replay():
    os.environ.setdefault("DS_BROWSER_LIB", str(ROOT / "build-py" / "libds_browser.so"))
    spec = importlib.util.spec_from_file_location("replay", LESSONS / "replay.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class TestPlaygroundWalkthroughs:
    def _walks(self):
        """Each example's walkthroughs as the playground's engine answers them, with the diagrams the page draws."""
        replay = _replay()
        spec = importlib.util.spec_from_file_location(
            "build", ROOT / "playground" / "build.py"
        )
        build = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(build)
        for example in build.showcases():
            out = replay.engine(example["files"])
            drawn = {
                d["id"]
                for d in out["diagrams"]
                if d["kind"] != "walkthrough" and d.get("svg")
            }
            for walk in out["walkthroughs"]:
                yield example["id"], walk, drawn

    def test_every_offered_walkthrough_plays_over_diagrams_the_page_draws(self) -> None:
        # the playground plays walkthroughs (REQ-00347-2, DS-696): the engine answers them beside the diagrams, and
        # each step of one it offers shows a diagram the page draws, so the player has its drawing; a step that names
        # a diagram always does, so only a map step (no show:) keeps a walkthrough from the player (DS-1162)
        played = set()
        for example, walk, drawn in self._walks():
            assert walk["steps"], (example, walk["name"])
            for step in walk["steps"]:
                assert step["diagram"] in drawn or step["diagram"] == "", (
                    example,
                    walk["name"],
                    step["title"],
                )
            if all(step["diagram"] in drawn for step in walk["steps"]):
                played.add(walk["name"])
        assert "WALK_Buy" in played

    def test_a_walkthrough_with_a_map_step_is_listed_and_not_offered_to_the_player(
        self,
    ) -> None:
        # the player plays diagram steps only (REQ-00347-2, REQ-00242-2): driftspec's own WALK_AcrossTheMap and
        # WALK_TopDown walk the map; the page gives the player only walkthroughs whose every step it draws, and the
        # pane of another lists it, its steps and title, with no button
        mapped = {
            walk["name"]
            for example, walk, drawn in self._walks()
            if any(s["diagram"] == "" for s in walk["steps"])
        }
        assert {"WALK_AcrossTheMap", "WALK_TopDown"} <= mapped
        page = (ROOT / "playground" / "web" / "index.html").read_text()
        assert (
            "const playable = (out.walkthroughs || []).filter((w) => w.steps.every((st) => drawn[st.diagram]));"
            in page
        )
        assert "walks.set(playable, drawn," in page
        assert 'k < 0 ? `<div class="walk-play">${says}</div>`' in page

    def test_the_page_plays_walkthroughs_with_the_viewers_player(self) -> None:
        # one player for both pages (DS-696): the playground loads the viewer's and its build ships it
        page = (ROOT / "playground" / "web" / "index.html").read_text()
        assert '<script src="walkplayer.js"></script>' in page and "walkPlayer(" in page
        assert '"walkplayer.js"' in (ROOT / "playground" / "build.py").read_text()
