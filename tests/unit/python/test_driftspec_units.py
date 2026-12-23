"""driftspec, the package, unit by unit: each function and the Workspace asked of a small design."""

import os
import re

import driftspec
import pytest
from driftspec import (
    Workspace,
    check,
    expected_at,
    files,
    line,
    load,
    page,
    read,
    render,
    session,
    severities,
)

__covers__ = (
    files,
    read,
    load,
    check,
    render,
    page,
    expected_at,
    session,
    severities,
    line,
    Workspace,
    driftspec.NotImplemented,
)

DESIGN = (
    "package p {\n"
    "  module m {\n"
    "    class C {\n"
    "      + n: int\n"
    "      + run() -> int\n"
    "    }\n"
    "    function f() -> int\n"
    "  }\n"
    "}\n"
    "\n"
    "diagram CL_P {\n"
    "  kind: class\n"
    "  include: p@m::*\n"
    "}\n"
)
FILES = {"a.ds": DESIGN}
BEHAVIOUR = (
    "package p {\n"
    "  requirement REQ-00001-2: The C shall run\n"
    "  module m {\n"
    "    class C {\n"
    "      + run() -> int\n"
    "    }\n"
    "    function f() -> int\n"
    "    sequence C::run {\n"
    "      -> f() -> x\n"
    "      return x\n"
    "    }\n"
    "  }\n"
    "}\n"
)


@pytest.fixture
def directory(tmp_path):
    (tmp_path / "a.ds").write_bytes(
        DESIGN.encode()
    )  # as written, on every system: read() gives the bytes
    (tmp_path / "notes.txt").write_text("not a design")
    (tmp_path / "sub").mkdir()
    (tmp_path / "sub" / "b.ds").write_text("package q { }\n")
    return str(tmp_path)


class TestSession:
    def test_the_live_session_is_called_and_coloured_as_ds_is(self):
        said = session()
        assert (said["tool"], said["things"][0]) == ("DriftSpec", "box")
        assert (said["name"], said["command"], said["folder"]) == (
            "driftspec live",
            "driftspec-live",
            ".driftspec",
        )
        assert {"package", "requirement", "never"} <= set(said["words"])
        assert re.fullmatch(said["ids"], "REQ-00001-1")
        assert not re.fullmatch(said["ids"], "every-class")


class TestSeverities:
    def test_the_table_says_of_each_severity_whether_it_fails_is_kept_apart_and_how_an_editor_shows_it(
        self,
    ):
        table = severities()
        assert table and all(
            set(s) == {"name", "fails", "keptApart", "editor"} for s in table
        )
        assert {s["editor"] for s in table} <= {
            "error",
            "warning",
            "information",
            "hint",
        }
        assert any(s["fails"] for s in table) and any(s["keptApart"] for s in table)


class TestFiles:
    def test_the_ds_files_below_a_folder_sorted_and_only_its_own_when_not_nested(
        self, tmp_path
    ):
        (tmp_path / "in").mkdir()
        for name in ("b.ds", "a.ds", "notes.txt", "in/c.ds"):
            (tmp_path / name).write_text("package p { }\n")
        assert files(tmp_path) == [
            str(tmp_path / n) for n in ("a.ds", "b.ds", "in/c.ds")
        ]
        assert files(tmp_path, nested=False) == [
            str(tmp_path / n) for n in ("a.ds", "b.ds")
        ]
        assert files(tmp_path / "nowhere") == []


class TestRead:
    def test_a_directory_gives_its_ds_files_and_nothing_else(self, directory):
        files = read(directory)
        assert sorted(os.path.relpath(p, directory) for p in files) == [
            "a.ds",
            os.path.join("sub", "b.ds"),
        ]
        assert (
            files[os.path.join(directory, "a.ds")] == DESIGN.encode()
        )  # as its bytes: the engine reads the encoding (DS-411)

    def test_a_mapping_is_given_as_it_is(self):
        assert read({"x.ds": "package x { }\n"}) == {"x.ds": "package x { }\n"}
        assert read({"x.ds": b"package x { }\n"}) == {
            "x.ds": b"package x { }\n"
        }  # bytes stay bytes (DS-411)

    def test_a_path_that_is_no_directory_is_refused(self, tmp_path):
        with pytest.raises(NotADirectoryError):
            read(str(tmp_path / "nowhere"))


class TestLoad:
    def test_the_model_holds_every_entity_by_its_identity(self):
        model = load(FILES)
        assert model.find("p@m::C").kind == "class"
        assert model.find("p@m::f").kind == "function"
        assert not model.findings


class TestCheck:
    def test_a_clean_design_counts_no_error(self):
        report = check(FILES)
        assert report.errors == 0 and report.counts["findings"] == len(report.findings)

    def test_a_syntax_error_is_counted(self):
        report = check({"a.ds": "package p {\n"})
        assert report.errors >= 1 and report.findings[0].location.file == "a.ds"


class TestRender:
    def test_a_diagram_draws_and_one_the_design_lacks_draws_nothing(self):
        assert "C" in render(FILES, "CL_P", "text")
        assert render(FILES, "CL_None", "text") == ""


class TestNotImplemented:
    def test_it_is_a_not_implemented_error_that_names_the_document_and_the_technology(
        self,
    ):
        failure = driftspec.NotImplemented(
            "the diagram is not written in yaml; there is: svg", "diagram", "yaml"
        )
        assert isinstance(failure, NotImplementedError)
        assert (str(failure), failure.document, failure.technology) == (
            "the diagram is not written in yaml; there is: svg",
            "diagram",
            "yaml",
        )

    def test_a_workspace_raises_it_for_a_format_the_engine_does_not_write(self):
        with pytest.raises(driftspec.NotImplemented) as raised:
            Workspace(FILES).render("CL_P", "yaml")
        assert (raised.value.document, raised.value.technology) == ("diagram", "yaml")


class TestPage:
    def test_the_viewer_is_one_page(self):
        assert (
            page(FILES, "p", ["p@m::C"]).lstrip().lower().startswith("<!doctype html")
        )


class TestExpectedAt:
    def test_the_grammar_names_what_it_takes_at_the_start_of_a_file(self):
        words = expected_at("", 0, 0)
        assert "package" in words


class TestWorkspace:
    def test_it_answers_about_the_design_it_holds(self):
        ws = Workspace(FILES)
        assert ws.model().find("p@m::C").name == "C"
        assert ws.report().errors == 0
        assert ws.find("p@m::C").kind == "class" and ws.find("p@nowhere") is None
        assert "p@m::C" in ws.members("p@m")
        assert ws.parent("p@m::C") == "p@m"
        assert "p@m::C::n" in ws.children("p@m::C")
        assert all(r.source == "p@m::C" for r in ws.relations_from("p@m::C"))
        assert all(r.target == "p@m::C" for r in ws.relations_to("p@m::C"))
        assert all("p@m::C" in (r.source, r.target) for r in ws.touching("p@m::C"))
        assert "C" in ws.render("CL_P", "text") and ws.render("CL_None") == ""
        assert {a.id for a in ws.shows("CL_P")} >= {"p@m::C"}
        assert ws.page("p", ("p@m::C",)).lstrip().lower().startswith("<!doctype html")

    def test_it_lays_out_a_behaviour_as_written_and_walks_it(self):
        ws = Workspace({"b.ds": BEHAVIOUR})
        seq = "p@m::C::run::sequence"
        tree = ws.tree(seq)
        assert (
            tree.sequence == seq
            and [m for m, _ in tree.messages] == [seq + "::m0", seq + "::m1"]
            and tree.frames == ()
        )
        assert [s.message for s in ws.steps(seq)] == [seq + "::m0", seq + "::m1"]
        assert [(w.message, w.depth) for w in ws.walk(seq)] == [
            (seq + "::m0", 1),
            (seq + "::m1", 1),
        ]
        assert ws.revision_of("REQ-00001") == "REQ-00001-2"
        assert isinstance(ws.ask("diagrams"), list)

    def test_each_workspace_keeps_its_own_model(self):
        one, other = Workspace(FILES), Workspace({"b.ds": "package q { }\n"})
        assert one.find("p") and not other.find("p")
        assert other.find("q") and not one.find("q")


def test_the_package_says_the_engines_version():
    assert driftspec.__version__


class TestLine:
    """The hook that reads the Delta tab's line: which ds it runs and what it gives back, the command doubled."""

    @pytest.fixture
    def ran(self, monkeypatch):
        import shutil
        import subprocess
        import sysconfig

        calls = []
        answer = {
            "returncode": 0,
            "stdout": '{"entries": []}\n{"title": "t"}\n',
            "stderr": "",
        }
        monkeypatch.setattr(sysconfig, "get_path", lambda name: "/nowhere")
        monkeypatch.setattr(
            shutil, "which", lambda name: "/bin/ds" if name == "ds" else None
        )

        def run(command, **_):
            calls.append(command)
            return subprocess.CompletedProcess(
                command, answer["returncode"], answer["stdout"], answer["stderr"]
            )

        monkeypatch.setattr(subprocess, "run", run)
        return calls, answer

    def test_it_runs_ds_history_as_line_and_gives_its_lines(self, ran, tmp_path):
        calls, _ = ran
        assert line(tmp_path) == ['{"entries": []}', '{"title": "t"}']
        assert calls == [["/bin/ds", "history", str(tmp_path), "-f", "line"]]

    def test_what_ds_says_when_it_fails_is_the_error(self, ran, tmp_path):
        _, answer = ran
        answer.update(returncode=2, stdout="", stderr="no-history: not in git\n")
        with pytest.raises(RuntimeError, match="no-history: not in git"):
            line(tmp_path)

    def test_no_ds_anywhere_is_an_error(self, ran, monkeypatch, tmp_path):
        import shutil

        monkeypatch.setattr(shutil, "which", lambda name: None)
        with pytest.raises(RuntimeError, match="no ds command"):
            line(tmp_path)
