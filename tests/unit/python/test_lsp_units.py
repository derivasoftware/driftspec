"""driftspec.lsp, unit by unit: each feature of the DesignServer and each question of an Editor asked directly, the
editor's side stood in for by a client double that holds the buffers and records what is published."""

import asyncio
import os
from types import SimpleNamespace

import pytest
from lsprotocol import types as lsp

import driftspec
import driftspec.lsp as server
from driftspec.lsp import (
    DesignServer,
    Editor,
    Kinds,
    holds_ds,
    is_index,
    location_of,
    main,
    on_disk,
    on_windows_drive,
    optional,
    path_of,
    range_of,
    uri_of,
)

__covers__ = (
    DesignServer,
    Editor,
    Kinds,
    path_of,
    uri_of,
    holds_ds,
    location_of,
    range_of,
    is_index,
    on_disk,
    on_windows_drive,
    optional,
    main,
)

DESIGN = (
    "package p {\n"
    "  module m {\n"
    "    class C {\n"
    "      + n: int\n"
    "    }\n"
    "    class D {\n"
    "      + c: C\n"
    "    }\n"
    "  }\n"
    "}\n"
    "\n"
    "diagram CL_P {\n"
    "  kind: class\n"
    "  include: p@m::*\n"
    "}\n"
)


class Doc:
    def __init__(self, source: str):
        self.source = source
        self.lines = source.splitlines(True)


class Client:
    """What the features read of pygls' LanguageServer: the root, the buffers, and where diagnostics go."""

    def __init__(self, root: str):
        self.workspace = SimpleNamespace(
            root_path=root, text_documents={}, get_text_document=self.document
        )
        self.published: list[lsp.PublishDiagnosticsParams] = []

    def document(self, uri: str) -> Doc:
        if uri not in self.workspace.text_documents:
            with open(path_of(uri), encoding="utf-8") as fh:
                self.workspace.text_documents[uri] = Doc(fh.read())
        return self.workspace.text_documents[uri]

    def text_document_publish_diagnostics(self, params) -> None:
        self.published.append(params)


@pytest.fixture
def srv():
    """A server of its own for each test: it keeps its designs between requests, and nothing else does."""
    return DesignServer()


@pytest.fixture
def project(tmp_path):
    root = os.path.realpath(tmp_path)
    design = os.path.join(root, "design")
    os.makedirs(os.path.join(design, "core"))
    with open(os.path.join(design, "p.ds"), "w") as fh:
        fh.write(DESIGN)
    with open(os.path.join(design, "core", "q.ds"), "w") as fh:
        fh.write("package q { }\n")
    return root, design, Client(root)


def at(path: str, line: int, character: int) -> SimpleNamespace:
    return SimpleNamespace(
        text_document=SimpleNamespace(uri=uri_of(path)),
        position=lsp.Position(line, character),
    )


class TestPaths:
    def test_a_uri_and_a_path_say_the_same_file(self, tmp_path):
        path = os.path.join(os.path.realpath(tmp_path), "a b.ds")
        assert uri_of(path) == "file://" + path
        assert path_of("file://" + path.replace(" ", "%20")) == path

    def test_a_buffer_that_is_no_file_is_named_by_its_uri(self):
        assert (
            not on_disk("untitled:Untitled-1")
            and on_disk("file:///a.ds")
            and on_disk("/a.ds")
        )
        assert (
            path_of("untitled:Untitled-1")
            == uri_of("untitled:Untitled-1")
            == "untitled:Untitled-1"
        )

    def test_a_windows_drive_starts_a_path_and_no_scheme_does(self):  # DS-844
        assert on_windows_drive("C:/work/a.ds") and on_windows_drive("d:\\a.ds")
        assert not on_windows_drive("file:///C:/a.ds") and not on_windows_drive(
            "untitled:Untitled-1"
        )
        assert not on_windows_drive("/home/a.ds") and not on_windows_drive("C:")

    def test_a_folder_holds_ds_when_a_file_in_it_ends_so(self, project):
        _, design, _ = project
        assert (
            holds_ds(design)
            and not holds_ds(os.path.dirname(design))
            and not holds_ds(os.path.join(design, "nowhere"))
        )


class TestWorkspaceOf:
    def test_a_file_belongs_to_the_folder_above_that_holds_ds_files_too(
        self, project, srv
    ):
        _, design, client = project
        assert srv.workspace_of(client, os.path.join(design, "core", "q.ds")) == design
        assert srv.workspace_of(client, os.path.join(design, "p.ds")) == design

    def test_the_buffers_win_over_the_disk(self, project):
        _, design, client = project
        path = os.path.join(design, "p.ds")
        client.workspace.text_documents[uri_of(path)] = Doc("package unsaved { }\n")
        files = Editor(design).files(client)
        assert files[path] == "package unsaved { }\n" and len(files) == 2


class TestRefresh:
    def test_each_file_of_the_design_gets_its_diagnostics_and_a_clean_one_is_cleared(
        self, project, srv
    ):
        _, design, client = project
        path = os.path.join(design, "p.ds")
        client.workspace.text_documents[uri_of(path)] = Doc("package p {\n")
        srv.changed(client, at(path, 0, 0))
        wrong = [p for p in client.published if p.uri == uri_of(path)]
        assert (
            wrong
            and wrong[-1].diagnostics
            and wrong[-1].diagnostics[0].severity == lsp.DiagnosticSeverity.Error
        )
        client.workspace.text_documents[uri_of(path)] = Doc(DESIGN)
        client.published.clear()
        srv.changed(client, at(path, 0, 0))
        assert [p.diagnostics for p in client.published if p.uri == uri_of(path)] == [
            []
        ]

    def test_a_document_s_design_is_loaded_once(self, project, srv):
        _, design, client = project
        editor = srv.editor_of(client, uri_of(os.path.join(design, "p.ds")))
        assert (
            editor.root == design
            and srv.editor_of(client, uri_of(os.path.join(design, "core", "q.ds")))
            is editor
        )
        assert editor.typed() is editor.typed()

    def test_a_change_reloads_the_workspace_it_keeps_and_reads_the_model_only_when_asked(
        self, project, srv
    ):
        _, design, client = project
        path = os.path.join(design, "p.ds")
        editor = srv.editor_of(client, uri_of(path))
        kept, editor.model = editor.workspace, editor.typed()
        client.workspace.text_documents[uri_of(path)] = Doc(
            DESIGN.replace("package p {", "package p {\n  // a comment")
        )
        srv.changed(client, at(path, 0, 0))
        assert (
            editor.workspace is kept and editor.model is None
        )  # reloaded in place, the model not read
        assert editor.typed() is editor.model  # read when a request asks


class TestRange:
    """What a diagnostic spans (DS-628): never one character in front of a name."""

    SOURCE = "package p {\n  class Dup { }\n  rel ação -> X\n}\n"

    def span(self, line, column, end_line=0, end_column=0):
        r = range_of(
            driftspec.Location("f.ds", line, column, end_line, end_column), self.SOURCE
        )
        return (r.start.line, r.start.character, r.end.line, r.end.character)

    def test_the_name_at_the_column_when_the_engine_gives_no_end(self):
        assert self.span(2, 3) == (1, 2, 1, 7)  # class
        assert self.span(2, 9) == (1, 8, 1, 11)  # Dup

    def test_a_brace_or_an_arrow_is_one_character(self):
        assert self.span(1, 11) == (0, 10, 0, 11)

    def test_the_engine_s_span_when_it_ends_on_the_finding_s_line(self):
        assert self.span(2, 3, 2, 16) == (1, 2, 1, 15)

    def test_a_span_over_several_lines_is_the_name_it_starts_with(self):
        assert self.span(1, 1, 4, 2) == (0, 0, 0, 7)

    def test_columns_count_bytes_and_the_range_counts_characters(self):
        assert self.span(3, 14) == (
            2,
            11,
            2,
            12,
        )  # the arrow after ação: byte 13, character 11

    def test_a_place_past_the_text_is_still_one_character(self):
        assert self.span(9, 4) == (8, 3, 8, 4)


class TestEdited:
    """An edit waits for the typing to pause (DS-628)."""

    def test_with_no_event_loop_an_edit_is_checked_at_once(self, project, srv):
        _, design, client = project
        srv.edited(client, at(os.path.join(design, "p.ds"), 0, 0))
        assert client.published and not srv.pending

    def test_edits_in_a_row_are_checked_once_after_the_pause(self, project, srv):
        _, design, client = project
        path = os.path.join(design, "p.ds")
        checked = []
        srv.changed = lambda ls, params: checked.append(
            params
        )  # what the pause leads to, recorded

        async def type_three():
            for _ in range(3):
                srv.edited(client, at(path, 0, 0))
            assert checked == [] and len(srv.pending) == 1
            await asyncio.sleep(server.DEBOUNCE * 3)

        asyncio.run(type_three())
        assert len(checked) == 1

    def test_a_request_reads_what_was_typed_and_runs_the_check_an_edit_waits_on(
        self, project, srv
    ):
        _, design, client = project
        path = os.path.join(design, "p.ds")
        editor = srv.editor_of(client, uri_of(path))

        async def edit_then_ask():
            client.workspace.text_documents[uri_of(path)] = Doc("package p {\n")
            client.published.clear()
            srv.edited(client, at(path, 0, 0))
            assert srv.pending and not client.published
            assert srv.editor_of(client, uri_of(path)) is editor
            assert (
                not srv.pending
                and [p for p in client.published if p.uri == uri_of(path)][
                    -1
                ].diagnostics
            )

        asyncio.run(edit_then_ask())

    def test_a_save_checks_at_once_and_drops_what_an_edit_waited_on(self, project, srv):
        _, design, client = project
        path = os.path.join(design, "p.ds")

        async def edit_then_save():
            srv.edited(client, at(path, 0, 0))
            assert srv.pending
            srv.changed(client, at(path, 0, 0))
            assert not srv.pending and client.published

        asyncio.run(edit_then_save())


class TestNames:
    def test_the_word_under_the_cursor_and_what_it_names(self, project, srv):
        _, design, client = project
        path = os.path.join(design, "p.ds")
        editor = srv.editor_of(client, uri_of(path))
        assert srv.word_at(client, uri_of(path), lsp.Position(6, 11)) == "C"
        assert srv.word_at(client, uri_of(path), lsp.Position(99, 0)) == ""
        (found,) = editor.entities_for("C")
        assert (
            found.id == "p@m::C"
            and editor.entities_for("p@m::D")[0].id == "p@m::D"
            and editor.entities_for("") == []
        )
        where = location_of(found)
        assert where.uri == uri_of(path) and where.range.start == lsp.Position(2, 4)

    def test_definition_references_and_hover_answer_from_the_model(self, project, srv):
        _, design, client = project
        path = os.path.join(design, "p.ds")
        assert [
            d.range.start.line for d in srv.definition(client, at(path, 6, 11))
        ] == [2]
        assert [
            r.range.start.line for r in srv.references(client, at(path, 2, 11))
        ] == [6]
        said = srv.hover(client, at(path, 2, 11))
        assert (
            "`p@m::C`" in said.contents.value
            and srv.hover(client, at(path, 0, 0)) is None
        )

    def test_completion_offers_the_grammar_and_the_names_declared(self, project, srv):
        _, design, client = project
        labels = {
            i.label
            for i in srv.completion(
                client, at(os.path.join(design, "p.ds"), 0, 0)
            ).items
        }
        assert "package" in labels and {"C", "D"} <= labels

    def test_the_outline_lists_the_declarations_of_the_file(self, project, srv):
        _, design, client = project
        names = [
            s.name for s in srv.symbols(client, at(os.path.join(design, "p.ds"), 0, 0))
        ]
        assert {"p", "m", "C", "D", "n", "c"} <= set(names)


class TestReceivers:
    """Who a message can go to is asked only inside a sequence (DS-847, the review of !561): the walk up stops at the
    first block around the line, and a state machine written after a sequence is not that sequence."""

    TEXT = (
        "package p {\n  module m {\n    class Cart {\n      + stock: int\n      + add(item: int) -> bool\n    }\n"
        "    sequence Cart::add {\n      local box: int\n      opt nothing to add {\n        return false\n      }\n"
        "      return true\n    }\n    state Cart {\n      initial Open\n      Open -> Paid on pay\n    }\n  }\n}\n"
    )

    def asked(self, tmp_path, srv, after: str, typed: str):
        design = os.path.join(os.path.realpath(tmp_path), "design")
        os.makedirs(design, exist_ok=True)
        path = os.path.join(design, "p.ds")
        with open(path, "w") as fh:
            fh.write(self.TEXT)
        client = Client(os.path.realpath(tmp_path))
        editor = srv.editor_of(client, uri_of(path))
        lines = self.TEXT.split("\n")
        at = next(i for i, l in enumerate(lines) if after in l) + 1
        lines.insert(at, typed)
        return dict(editor.receivers(lines, at))

    def test_in_a_state_machine_after_a_sequence_nothing(self, tmp_path, srv):
        assert self.asked(tmp_path, srv, "Open -> Paid on pay", "      Open -> ") == {}

    def test_in_a_sequence_and_in_its_frames_its_names(self, tmp_path, srv):
        in_sequence = self.asked(tmp_path, srv, "local box: int", "      self -> ")
        assert in_sequence == {
            "box": "local",
            "item": "parameter",
            "stock": "attribute",
            "add": "method",
        }
        assert (
            self.asked(tmp_path, srv, "return false", "        self -> ")["box"]
            == "local"
        )


class TestSubject:
    def test_a_diagram_an_entity_or_what_the_cursor_is_written_in(self, project, srv):
        _, design, client = project
        path = os.path.join(design, "p.ds")
        uri = uri_of(path)
        editor = srv.editor_of(client, uri)
        assert editor.subject_of("CL_P") == ("diagram", "CL_P") and editor.subject_of(
            "D"
        ) == ("entity", "p@m::D")
        assert editor.subject_of("nothing") == ("", "")
        assert srv.subject_at(client, editor, uri, 11, 10) == ("diagram", "CL_P")
        assert srv.subject_at(client, editor, uri, 0, 0, "D") == ("entity", "p@m::D")
        assert srv.subject_at(client, editor, uri, 7, 0) == (
            "entity",
            "p@m::D::c",
        )  # below a member: the nearest declaration above
        assert (
            editor.enclosing(path, 2).id == "p@m::C"
            and editor.enclosing("elsewhere.ds", 3) is None
        )

    def test_a_member_is_drawn_through_the_class_that_holds_it(self, project, srv):
        _, design, client = project
        editor = srv.editor_of(client, uri_of(os.path.join(design, "p.ds")))
        files, name = editor.with_focus({"p.ds": DESIGN}, "p@m::C::n")
        assert (
            name == "__Focus"
            and "include: p@m::C\n" in files["__focus__.ds"]
            and files["p.ds"] == DESIGN
        )

    def test_the_optional_arguments_come_through_as_given(self):
        assert (
            optional(()) == (0, "")
            and optional((80, "C")) == (80, "C")
            and optional((None, None)) == (0, "")
        )


KINDS = """package q {
  module m {
    class V <<*>> {
      operator *(k: float) -> V
    }
    class Order {
      - open: bool = true
      + close() -> void
      + tidy() -> void
    }
    state Order {
      Open if open
      Closed if not open
      Open -> Closed on close
    }
    rule every-class-holds-something {
      title: a class holds something
      for class c in q@m
      holds m in c
    }
  }
  usecase UC-00001-1 {
    title: Close an order
    outcome default: it is closed
  }
}
"""


class TestWhatALineIsWrittenIn:
    """What a line is written in is the nearest declaration above it, whatever its kind (DS-427): its category is the
    metamodel's, and the editor keeps no table of kinds of its own. A rule or a state line found the method above it
    before; an operator and an outcome were passed over."""

    def test_an_operator_a_state_a_rule_and_an_outcome_line_find_themselves(
        self, tmp_path, srv
    ):
        design = os.path.join(os.path.realpath(tmp_path), "design")
        os.makedirs(design)
        path = os.path.join(design, "q.ds")
        with open(path, "w") as fh:
            fh.write(KINDS)
        editor = srv.editor_of(Client(os.path.realpath(tmp_path)), uri_of(path))
        found = {
            line + 1: editor.enclosing(path, line).id for line in (3, 7, 11, 13, 17, 23)
        }
        assert (
            found
            == {
                4: "q@m::V::operator*",  # an operator, as a method is
                8: "q@m::Order::close",
                12: "q@m::Order::state",  # a state line: the machine, not the method above it
                14: "q@m::Order::state",
                18: "q@m::every-class-holds-something",  # a rule line: the rule
                24: "UC-00001-1::default",  # an outcome: itself, not its use case
            }
        )

    def test_each_is_drawn_through_what_shows_it(self, tmp_path, srv):
        design = os.path.join(os.path.realpath(tmp_path), "design")
        os.makedirs(design)
        path = os.path.join(design, "q.ds")
        with open(path, "w") as fh:
            fh.write(KINDS)
        editor = srv.editor_of(Client(os.path.realpath(tmp_path)), uri_of(path))

        def drawn(identity: str) -> list[str]:
            return editor.with_focus({"q.ds": KINDS}, identity)[0][
                "__focus__.ds"
            ].split("\n")[1:3]

        assert drawn("q@m::V::operator*") == ["  kind: class", "  include: q@m::V"]
        assert drawn("q@m::Order::state") == [
            "  kind: class",
            "  include: q@m::Order",
        ]  # a state: its subject
        assert drawn("q@m::every-class-holds-something") == [
            "  kind: class",
            "  include: q@m",
        ]  # a rule: its box
        assert drawn("UC-00001-1::default") == [
            "  kind: requirement",
            "  include: UC-00001-1",
        ]  # an artefact


class TestSeeing:
    def test_draw_gives_the_diagram_or_the_entity_as_text(self, project, srv):
        _, design, client = project
        uri = uri_of(os.path.join(design, "p.ds"))
        drawn = srv.draw(client, uri, 11, 10)
        assert drawn["title"] == "CL_P" and "C" in drawn["text"]
        assert srv.draw(client, uri, 2, 11, 60)["title"] == "p@m::C"
        blank = uri_of(os.path.join(design, "blank.ds"))
        client.workspace.text_documents[blank] = Doc("\n")
        assert "nothing in" in srv.draw(client, blank, 0, 0, 0, "zzz")["text"]

    def test_view_writes_the_page_framed_where_asked_and_opens_it(
        self, project, srv, monkeypatch
    ):
        import webbrowser

        root, design, client = project
        opened = []
        monkeypatch.setenv("HOME", root)
        monkeypatch.setattr("shutil.which", lambda name: None)
        monkeypatch.setattr(webbrowser, "open", opened.append)
        answer = srv.view(client, uri_of(os.path.join(design, "p.ds")), 11, 10)
        assert set(answer["focus"]) >= {"p@m::C", "p@m::D"} and opened == [
            answer["path"]
        ]
        assert answer["path"].startswith(root) and os.path.getsize(answer["path"]) > 0
        assert srv.view(client, uri_of(os.path.join(design, "p.ds")), 2, 11)[
            "focus"
        ] == ["p@m::C"]


class TestKinds:
    def test_every_kind_the_door_names_is_a_kind_of_the_language(self):
        declared = {
            k["kind"]
            for k in driftspec.load({"p.ds": "package p { }\n"}).metamodel["kinds"]
        }
        assert Kinds.named() <= declared, Kinds.named() - declared

    def test_every_field_hover_says_is_a_field_of_some_kind(self):
        fields = {
            f["name"]
            for k in driftspec.load({"p.ds": "package p { }\n"}).metamodel["kinds"]
            for f in k.get("fields", [])
        }
        assert set(Kinds.HOVER) <= fields, set(Kinds.HOVER) - fields


def test_main_speaks_on_stdio(monkeypatch):
    spoke = []
    monkeypatch.setattr(
        server.LanguageServer, "start_io", lambda self: spoke.append(True)
    )
    main([])
    main(["--stdio"])  # what an editor may pass
    assert spoke == [True, True]


def test_main_says_its_version_and_its_help_and_does_not_wait(monkeypatch, capsys):
    monkeypatch.setattr(
        server.LanguageServer,
        "start_io",
        lambda self: pytest.fail("the server started"),
    )
    main(["--version"])
    assert capsys.readouterr().out == f"driftspec-lsp {driftspec.__version__}\n"
    main(["--help"])
    assert "driftspec-lsp" in capsys.readouterr().out
