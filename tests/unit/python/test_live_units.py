"""driftspec.live, unit by unit: the command line, each command against a session served on a free
port."""

import io
import json
import os

import drift_core.live.live_http as live_http
import driftspec
import pytest
from drift_core.live import engine
from driftspec.live import CitedTests, Command, asking, main, serving
from live_fixtures import free_port, no_browser, session, ws  # noqa: F401 (fixtures)

__covers__ = (CitedTests, Command, asking, main, serving)

KETTLE = {
    "k.ds": "package k {\n  verification VER-00001-1 {\n    title: Boils\n    method: test\n  }\n}\n"
}


@pytest.fixture
def tests_file(tmp_path):
    path = tmp_path / "tests.json"
    path.write_text(
        '{"verifications": {"VER-00001-1": ["tests/test_k.py::test_boils"]}}'
    )
    return str(path)


class TestCitedTests:
    def test_a_workspace_is_loaded_with_the_tests_of_the_file(self, tests_file):
        loaded = CitedTests(tests_file).Workspace(KETTLE)
        cited = loaded.model().find("VER-00001-1")
        assert cited.fields["tests"] == "tests/test_k.py::test_boils"

    def test_anything_else_is_ds_s_own(self, tests_file):
        assert CitedTests(tests_file).files is driftspec.files


class TestServing:
    def test_the_tool_of_the_session_is_ds_with_the_tests_only_when_they_are_given(
        self, tests_file, monkeypatch
    ):
        monkeypatch.setattr(engine, "tool", None)
        served = []
        monkeypatch.setattr(
            "driftspec.live.serve", lambda ws, port, open_browser: served.append(ws)
        )
        serving(Command(["serve", "design", "--tests", tests_file]))
        assert isinstance(engine.tool, CitedTests)
        serving(Command(["serve", "design"]))
        assert engine.tool is driftspec
        assert served == ["design", "design"]

    def test_a_file_it_cannot_read_is_said_and_nothing_is_served(
        self, tmp_path, monkeypatch
    ):
        monkeypatch.setattr(engine, "tool", driftspec)
        with pytest.raises(SystemExit) as told:
            serving(Command(["serve", "design", "--tests", str(tmp_path / "no.json")]))
        assert "no.json" in str(told.value)


class TestMain:
    def test_each_command_calls_its_route(self, session, capsys):
        port = ["--port", str(session.port)]
        main(["note", "s@core::Broker", "two", "words", "--tone", "ok", *port])
        main(["highlight", "a", "b", "--add", *port])
        main(["focus", "s@core::Broker", *port])
        main(["isolate", "s@core", *port])
        assert (
            session.annotations.notes[0]["text"] == "two words"
            and session.annotations.notes[0]["tone"] == "ok"
        )
        assert [h["id"] for h in session.annotations.highlights] == [
            "a",
            "b",
        ] and session.isolated == ["s@core"]
        main(["clear", "highlights", *port])
        assert session.annotations.highlights == [] and session.annotations.notes
        session.comment("s@core::Broker", "why?")
        capsys.readouterr()
        main(["comments", "--peek", *port])
        assert (
            "why?" in capsys.readouterr().out
            and session.annotations.comments[0]["read"] is False
        )
        session.select("s@core::Broker", "Broker")
        main(["selection", *port])
        assert json.loads(capsys.readouterr().out)["label"] == "Broker"
        main(["state", *port])
        assert json.loads(capsys.readouterr().out)["version"] == 1

    def test_a_command_of_the_contract_prints_what_its_word_shows(
        self, session, capsys
    ):
        from drift_core.live.live_contract import LIVE

        state = next(op for op in LIVE.words() if op.word.word == "state")
        asking(state)(Command(["state", "--port", str(session.port)]))
        assert list(json.loads(capsys.readouterr().out)) == [
            "version",
            "counts",
            "error",
            "findings",
        ]

    def test_mcp_speaks_on_stdio_and_anything_else_prints_the_usage(
        self, session, monkeypatch, capsys
    ):
        monkeypatch.setattr(
            "sys.stdin",
            io.StringIO(json.dumps({"id": 1, "method": "tools/list"}) + "\n"),
        )
        main(["mcp", "--port", str(session.port)])
        assert json.loads(capsys.readouterr().out)["result"]["tools"]
        main(["what"])
        assert "python -m driftspec.live serve" in capsys.readouterr().out

    def test_serve_follows_the_workspace_on_the_port_given(
        self, ws, no_browser, monkeypatch
    ):
        import threading as real

        served, threads = [], []

        class Server:  # the HTTP server, stood in for: it records what it would serve
            daemon_threads = False

            def __init__(self, address, handler):
                self.server_address = ("127.0.0.1", 4800)
                served.append(handler)

            def serve_forever(self):
                served.append("served")

        class Thread:  # the watcher is not started: the session would follow the files for ever
            def __init__(self, target, daemon):
                threads.append(target)

            def start(self):
                pass

        monkeypatch.setattr(live_http, "ThreadingHTTPServer", Server)
        monkeypatch.setattr(
            live_http, "threading", type("T", (), {"Thread": Thread, "Lock": real.Lock})
        )
        main(["serve", ws, "--open", "--port", "4800"])
        assert served[-1] == "served" and no_browser == ["http://localhost:4800/"]
        assert threads[0].__self__.workspace == os.path.realpath(ws)


def test_main_says_its_version(capsys):
    main(["--version"])
    assert capsys.readouterr().out == f"driftspec-live {driftspec.__version__}\n"


def test_a_command_with_no_session_says_so_and_ends(free_port):
    import pytest

    with pytest.raises(
        SystemExit, match=f"driftspec-live: no live session on port {free_port}"
    ):
        main(["state", "--port", str(free_port)])
