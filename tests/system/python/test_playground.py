"""The playground's lessons, played to their end against the engine (DS-204).

Each lesson is replayed step by step with its solutions through the engine's one call for a page
(REQ-00113-1, built as libds_browser beside the Python face): every step must pass, no step the
reader does may pass before the reader acts, and every lesson must end with a clean model.
"""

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


class TestPlayground:
    def test_every_lesson_plays_to_a_clean_end(self) -> None:
        replay = _replay()
        folders = sorted(p for p in LESSONS.iterdir() if (p / "lesson.json").exists())
        assert len(folders) == 25
        failed = [f.name for f in folders if not replay.replay(f, False)]
        assert failed == []

    def test_every_example_checks_clean_and_has_a_title_in_both_languages(self) -> None:
        # the whole workspaces offered after the lessons (DS-236): driftspec's own design among them
        replay = _replay()
        spec = importlib.util.spec_from_file_location("build", ROOT / "playground" / "build.py")
        build = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(build)
        offered = build.showcases()
        assert {e["id"] for e in offered} >= {"driftspec", "hola", "shop", "states"}
        for example in offered:
            assert set(example["title"]) == {"en", "es"}, example["id"]
            out = replay.engine(example["files"])
            assert not [f for f in out["report"]["findings"] if f["severity"] != "info"], example["id"]
            assert out["diagrams"], example["id"]

    def test_the_example_of_the_home_page_draws_and_has_the_one_error_it_shows(self) -> None:
        # the home page (DS-258) shows an example made by the engine: two files beside the page. It draws
        # its classes and a sequence, lists two requirements each kept by a method, and carries one error
        # on purpose, which the page shows under its line
        replay = _replay()
        home = ROOT / "playground" / "web" / "home"
        out = replay.engine({p.name: p.read_text() for p in sorted(home.glob("*.ds"))})
        found = [(f["code"], f["location"]["file"]) for f in out["report"]["findings"] if f["severity"] != "info"]
        assert found == [("E-MSG-ARITY", "shop.ds")]
        assert {d["id"] for d in out["diagrams"]} >= {"CL_Store", "SEQ_Checkout"}
        kept = {a["id"]: a["keptBy"] for a in out["artefacts"] if a["kind"] == "requirement"}
        assert kept == {"REQ-00001-1": ["shop@store::Cart::total"], "REQ-00002-1": ["shop@store::Cart::checkout"]}

    def test_every_workspace_receives_its_requirements_in_the_reports_order(self) -> None:
        # the table's rows come ordered from the engine (DS-270, REQ-01550-1): each after the one it sits under, one
        # deeper; the tops use cases first, then requirements, then constraints; every one written once
        replay = _replay()
        spec = importlib.util.spec_from_file_location("build", ROOT / "playground" / "build.py")
        build = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(build)
        rank = {"usecase": 0, "requirement": 1, "constraint": 2}
        listed = 0
        for example in build.examples() + build.showcases():
            rows = replay.engine(example["files"])["artefacts"]
            ids = [r["id"] for r in rows]
            assert len(ids) == len(set(ids)), example["id"]
            depth, last_top = {}, -1
            for r in rows:
                if r["depth"] == 0:
                    assert rank.get(r["kind"], 3) >= last_top, (example["id"], r["id"])
                    last_top = rank.get(r["kind"], 3)
                else:
                    assert depth.get(r["parent"]) == r["depth"] - 1, (example["id"], r["id"])
                depth[r["id"]] = r["depth"]
            listed += len(rows)
        assert listed > 400  # the tour and driftspec's own design among them

    def test_every_lesson_speaks_english_and_spanish(self) -> None:
        import json

        for folder in sorted(p for p in LESSONS.iterdir() if (p / "lesson.json").exists()):
            lesson = json.loads((folder / "lesson.json").read_text())
            assert set(lesson["title"]) == {"en", "es"}, folder.name
            for step in lesson["steps"]:
                assert set(step["text"]) == {"en", "es"}, folder.name

    def test_the_small_lessons_come_before_the_tour_of_a_whole_design(self) -> None:
        # the page lists the small lessons first, then those that walk a whole workspace, the tour among them (DS-510)
        spec = importlib.util.spec_from_file_location("build", ROOT / "playground" / "build.py")
        build = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(build)
        lessons = build.examples()
        walks = [bool(e["lesson"].get("workspace")) for e in lessons]
        assert lessons[0]["id"] == "01-a-class" and lessons[-1]["id"] == "00-a-tour"
        assert walks == sorted(walks), "a lesson that walks a whole workspace comes after every small one"

    def test_the_home_page_plays_the_live_clip_and_the_clip_can_be_made_again(self) -> None:
        # the home page's live section shows a recorded clip (DS-510); what records it is kept beside the page
        page = (ROOT / "playground" / "web" / "index.html").read_text()
        for clip in ("live/live.webm", "live/live.mp4"):
            assert f'src="{clip}"' in page, clip
            assert (ROOT / "playground" / "web" / clip).stat().st_size > 100_000, clip
        recorder = ROOT / "playground" / "live"
        for name in ("make_clip.sh", "record.mjs", "rec.html", "shop.before.ds", "shop.after.ds", "README.md"):
            assert (recorder / name).is_file(), name
