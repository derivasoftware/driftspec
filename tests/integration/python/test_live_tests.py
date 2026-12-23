"""driftspec-live --tests (REQ-01771-1): the tests that cite each verification, from a file whoever reads them writes,
on the live page of a small design of its own."""

import base64
import json
import os
import re
import zlib

import driftspec
import pytest
from drift_core.live import engine
from drift_core.live.live_session import Live
from driftspec import live

__verifies__ = ("VER-01771-1",)

DESIGN = (
    "package kitchen {\n"
    "  requirement REQ-00001-1 {\n"
    "    title: The kettle shall boil the water\n"
    "    verification VER-00001-1 {\n"
    "      title: Unit tests boil the water\n"
    "      method: test\n"
    "    }\n"
    "  }\n"
    "}\n"
)


def drawn(page: str) -> str:
    """What a page draws, inflated as a browser does."""
    packed = re.search(r"const PACKED='([^']*)'", page)
    assert packed
    return zlib.decompress(base64.b64decode(packed[1])).decode()


@pytest.fixture
def ws(tmp_path):
    folder = tmp_path / "kitchen"
    folder.mkdir()
    (folder / "kitchen.ds").write_text(DESIGN)
    return folder


@pytest.fixture
def cited(tmp_path):
    """The file of tests, written with the ones given."""
    path = tmp_path / "tests.json"

    def write(*tests: str) -> str:
        path.write_text(json.dumps({"verifications": {"VER-00001-1": list(tests)}}))
        return str(path)

    return write


@pytest.fixture
def session(monkeypatch):
    """What the command would serve: the session is made and loaded, no port is opened."""
    monkeypatch.setattr(engine, "tool", driftspec)
    served = []

    def serve(folder, port, open_browser=False):
        made = Live(folder)
        made.reload()
        served.append(made)

    monkeypatch.setattr(live, "serve", serve)

    def start(*args: str) -> Live:
        live.main(["serve", *args])
        return served[-1]

    return start


def saved(ws, comment: str) -> None:
    """The design saved again with a comment more: the session follows its files, not the file of tests."""
    (ws / "kitchen.ds").write_text(DESIGN + f"// {comment}\n")


class TestLiveTests:
    def test_the_page_shows_the_tests_the_file_cites(self, ws, cited, session):
        assert "test_boils" not in drawn(session(str(ws)).page)
        path = cited("tests/test_kettle.py::test_boils")
        page = session(str(ws), "--tests", path).page
        assert "test_kettle.py::test_boils" in drawn(page)

    def test_the_file_is_read_again_on_each_reload(self, ws, cited, session):
        running = session(str(ws), "--tests", cited("tests/test_kettle.py::test_boils"))
        cited("tests/test_kettle.py::test_whistles")
        saved(ws, "one")
        running.reload()
        assert "test_whistles" in drawn(running.page)
        assert "test_boils" not in drawn(running.page)

    def test_a_file_that_breaks_is_said_and_the_session_goes_on(
        self, ws, cited, session
    ):
        path = cited("tests/test_kettle.py::test_boils")
        running = session(str(ws), "--tests", path)
        with open(path, "w") as out:
            out.write("{")
        saved(ws, "one")
        running.reload()
        assert "it is not JSON" in running.state()["error"]
        cited("tests/test_kettle.py::test_whistles")
        saved(ws, "one more")
        running.reload()
        assert not running.state()["error"]
        assert "test_whistles" in drawn(running.page)

    def test_a_session_is_not_started_with_a_file_it_cannot_read(
        self, ws, cited, session, tmp_path
    ):
        with pytest.raises(SystemExit) as missing:
            session(str(ws), "--tests", os.path.join(tmp_path, "nowhere.json"))
        assert "nowhere.json" in str(missing.value)
        (tmp_path / "list.json").write_text("[]")
        with pytest.raises(SystemExit) as wrong:
            session(str(ws), "--tests", str(tmp_path / "list.json"))
        assert 'no "verifications" object' in str(wrong.value)
