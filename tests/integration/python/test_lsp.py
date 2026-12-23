"""driftspec.lsp, the language server (REQ-00087-1), driven over stdio as an editor drives it."""

import os
import shutil
import subprocess
import sys

import driftspec
import pytest
from conftest import ROOT, uri

__verifies__ = ("VER-00096-2",)


@pytest.fixture
def server(hola, tmp_path, lsp):
    root = os.path.join(tmp_path, "hola")
    shutil.copytree(hola, root)
    return root, lsp(root)


def open_file(s, path):
    s.send(
        "textDocument/didOpen",
        {
            "textDocument": {
                "uri": uri(path),
                "languageId": "driftspec",
                "version": 1,
                "text": open(path).read(),
            }
        },
    )


def diagnostics_of(s, path, nonempty=False):
    return s.until(
        lambda m: m.get("method") == "textDocument/publishDiagnostics"
        and m["params"]["uri"] == uri(path)
        and (m["params"]["diagnostics"] or not nonempty)
    )["params"]["diagnostics"]


class TestLanguageServer:
    def test_a_buffer_typed_wrong_is_diagnosed_and_cleared_when_right(self, server):
        root, s = server
        path = os.path.join(root, "core", "Greeter.ds")
        text = open(path).read()
        open_file(s, path)
        s.send(
            "textDocument/didChange",
            {
                "textDocument": {"uri": uri(path), "version": 2},
                "contentChanges": [
                    {"text": text.replace("class Greeter", "clas Greeter")}
                ],
            },
        )
        assert diagnostics_of(s, path, nonempty=True)[0]["code"] == "E-SYNTAX"
        s.send(
            "textDocument/didChange",
            {
                "textDocument": {"uri": uri(path), "version": 3},
                "contentChanges": [{"text": text}],
            },
        )
        assert diagnostics_of(s, path) == []

    def test_a_name_leads_to_its_declaration_and_draws(self, server):
        root, s = server
        path = os.path.join(root, "server", "Server.ds")
        open_file(s, path)
        lines = open(path).read().splitlines()
        line = next(i for i, l in enumerate(lines) if "core::Greeter" in l)
        character = lines[line].index("Greeter") + 2
        found = s.call(
            "textDocument/definition",
            {
                "textDocument": {"uri": uri(path)},
                "position": {"line": line, "character": character},
            },
        )
        assert found and found[0]["uri"].endswith("core/Greeter.ds")
        drawn = s.call(
            "workspace/executeCommand",
            {
                "command": "driftspec.draw",
                "arguments": [uri(path), line, character, 120],
            },
        )
        assert drawn["title"] == "hola@core::Greeter" and "Greeter" in drawn["text"]

    @pytest.mark.verifies("VER-00833-1")
    @pytest.mark.parametrize("command", ["driftspec.draw", "driftspec.view"])
    @pytest.mark.parametrize(
        "rest", [[], [0], ["x", 0], [0, -1], [0, True], [0, 0, "abc"]]
    )
    def test_a_command_without_its_place_is_told_what_it_takes(
        self, server, command, rest
    ):
        root, s = server
        path = os.path.join(root, "server", "Server.ds")
        open_file(s, path)
        rid = s.send(
            "workspace/executeCommand",
            {"command": command, "arguments": [uri(path), *rest]},
            request=True,
        )
        error = s.until(lambda m: m.get("id") == rid)["error"]
        assert (
            error["code"] == -32602
            and ("the width" if len(rest) == 3 else "[uri, line, character]")
            in error["message"]
        )
        assert "Traceback" not in str(error)

    def test_the_outline_lists_every_declaration_of_the_file(self, server):
        # every kind the file declares, attributes and outcomes included; no message or frame (DS-122)
        root, s = server
        for name, expected in (
            ("core/Style.ds", {"Style", "apply", "emoji"}),
            ("usecases.ds", {"UC-00001-1", "default", "empty-name"}),
        ):
            path = os.path.join(root, name)
            open_file(s, path)
            names = {
                sym["name"]
                for sym in s.call(
                    "textDocument/documentSymbol", {"textDocument": {"uri": uri(path)}}
                )
            }
            assert expected <= names, (name, names)

    def test_completion_offers_every_kind_a_reference_names(self, server):
        # interfaces too, as the metamodel says a type can be one (DS-122)
        root, s = server
        path = os.path.join(root, "server", "Server.ds")
        open_file(s, path)
        found = s.call(
            "textDocument/completion",
            {
                "textDocument": {"uri": uri(path)},
                "position": {"line": 0, "character": 0},
            },
        )
        labels = {item["label"]: item.get("detail") for item in found["items"]}
        assert labels.get("shell") == "interface" and labels.get("Greeter") == "class"
        assert (
            "apply" not in labels
        )  # a member is named through its class, not offered alone

    def test_a_file_belongs_to_its_own_design_only(self, server, tmp_path):
        root, s = server
        other = os.path.join(
            tmp_path, "other"
        )  # a second design beside: its identities never meet hola's
        os.makedirs(other)
        with open(os.path.join(other, "a.ds"), "w") as fh:
            fh.write(
                "package hola {\n  requirement SREQ-00001-1: Another system requirement of the same number\n}\n"
            )
        path = os.path.join(root, "requirements.ds")
        open_file(s, path)
        assert not any(
            d["code"] == "E-DUPLICATE-IDENTITY" for d in diagnostics_of(s, path)
        )


class TestANewBuffer:
    NEW = "untitled:Untitled-1"

    def published(self, s, method, params):
        """What the server publishes for one notification: everything up to its answer to a request sent after it."""
        s.send(method, params)
        rid = s.send(
            "textDocument/documentSymbol",
            {"textDocument": {"uri": self.other}},
            request=True,
        )
        said = {}

        def seen(m):
            if m.get("method") == "textDocument/publishDiagnostics":
                said[m["params"]["uri"]] = [
                    d["code"] for d in m["params"]["diagnostics"]
                ]
            return m.get("id") == rid

        s.until(seen)
        return said

    @pytest.mark.verifies("VER-00836-1")
    def test_is_a_design_of_its_own_until_it_is_closed(
        self, tmp_path, lsp, monkeypatch
    ):
        # two designs that declare the same thing, in the folder the server is started in, as an editor starts it
        for name in ("one", "two"):
            os.makedirs(os.path.join(tmp_path, name))
            with open(os.path.join(tmp_path, name, "a.ds"), "w") as f:
                f.write(
                    "package p {\n  requirement REQ-00001-1 {\n    title: A thing\n  }\n}\n"
                )
        # the server is started in another folder: it finds driftspec where this test does, also from a relative path
        here = os.path.dirname(os.path.dirname(os.path.abspath(driftspec.__file__)))
        monkeypatch.setenv("PYTHONPATH", here, prepend=os.pathsep)
        monkeypatch.chdir(tmp_path)
        s = lsp(str(tmp_path))
        path = os.path.join(tmp_path, "one", "a.ds")
        self.other = uri(path)
        open_file(s, path)
        diagnostics_of(s, path)
        said = self.published(
            s,
            "textDocument/didOpen",
            {
                "textDocument": {
                    "uri": self.NEW,
                    "languageId": "driftspec",
                    "version": 1,
                    "text": "package q {\n  clas A {\n  }\n}\n",
                }
            },
        )
        assert set(said) == {self.NEW} and said[self.NEW][0] == "E-SYNTAX"
        names = s.call(
            "textDocument/documentSymbol", {"textDocument": {"uri": self.NEW}}
        )
        assert all(n["location"]["uri"] == self.NEW for n in names)
        assert self.published(
            s, "textDocument/didClose", {"textDocument": {"uri": self.NEW}}
        ) == {self.NEW: []}


class TestTheCommandLine:
    @pytest.mark.verifies("VER-00837-1")
    @pytest.mark.parametrize(
        "flag, says",
        [("--version", driftspec.__version__), ("--help", "prints this text and ends")],
    )
    def test_says_its_version_and_its_help_and_ends(self, flag, says):
        done = subprocess.run(
            [sys.executable, "-m", "driftspec.lsp", flag],
            input="",
            capture_output=True,
            text=True,
            timeout=120,
        )
        assert done.returncode == 0 and says in done.stdout


@pytest.mark.verifies("VER-00870-1")
class TestCompletionFitsThePlace:
    @pytest.fixture
    def shop(self, tmp_path, lsp):
        root = os.path.join(tmp_path, "shop")
        shutil.copytree(os.path.join(ROOT, "examples", "shop"), root)
        path = os.path.join(root, "shop.ds")
        return path, open(path).read(), lsp(root)

    def labels(self, shop, after, typed):
        """What is offered where `typed` is written on a line of its own after the line that holds `after`."""
        path, text, s = shop
        lines = text.split("\n")
        at = next(i for i, l in enumerate(lines) if after in l) + 1
        lines.insert(at, typed)
        s.send(
            "textDocument/didOpen",
            {
                "textDocument": {
                    "uri": uri(path),
                    "languageId": "driftspec",
                    "version": 1,
                    "text": "\n".join(lines),
                }
            },
        )
        found = s.call(
            "textDocument/completion",
            {
                "textDocument": {"uri": uri(path)},
                "position": {"line": at, "character": len(typed)},
            },
        )
        return {i["label"]: i.get("detail") for i in found["items"]}

    def test_after_an_annotation_only_what_it_may_name(self, shop):
        labels = self.labels(shop, "class Desk", "        @requirement ")
        assert {"REQ-00001-1", "SREQ-00001-1"} <= set(labels) and set(
            labels.values()
        ) == {"requirement"}

    def test_after_an_arrow_who_a_message_can_go_to(self, shop):
        labels = self.labels(shop, "local desk: shop@sales@desk::Desk", "    self -> ")
        assert labels["desk"] == "local" and labels["item"] == "parameter"
        assert not [l for l in labels if l.startswith(("REQ-", "SREQ-", "VER-", "UC-"))]

    def test_an_attribute_is_a_receiver_too(self, shop):
        assert (
            self.labels(shop, "sequence Desk::sell", "        self -> ")["counter"]
            == "attribute"
        )

    def test_in_a_frame_of_a_sequence_still_its_names(self, shop):
        labels = self.labels(
            shop, "opt the warehouse does not hold it", "          self -> "
        )
        assert labels["counter"] == "attribute"

    @pytest.mark.verifies("VER-01400-1")
    def test_in_a_group_still_its_names(self, shop):
        path, text, s = shop
        grouped = text.replace(
            "opt the warehouse does not hold it / sold-out {",
            "group the warehouse does not hold it {",
        )
        labels = self.labels(
            (path, grouped, s),
            "group the warehouse does not hold it",
            "          self -> ",
        )
        assert labels["counter"] == "attribute"

    def test_elsewhere_as_before(self, shop):
        labels = self.labels(shop, "module desk", "    ")
        assert "class" in labels and labels.get("Desk") == "class"


class TestSeverityThroughTheTable:
    """DS-386: the language server shows each finding as the severity table's editor mapping says, and no severity by
    its name; it publishes the findings only, never the coverage."""

    @pytest.mark.verifies("VER-00254-1")
    def test_each_diagnostic_carries_the_editor_mapping_of_its_finding_s_severity(
        self, tmp_path, lsp
    ):
        from collections import Counter

        import driftspec
        from driftspec.lsp import EDITOR

        root = os.path.join(tmp_path, "audit")
        shutil.copytree(os.path.join(ROOT, "tests", "corpus", "audit"), root)
        report = driftspec.check(root)
        editor = {s["name"]: EDITOR[s["editor"]] for s in driftspec.severities()}
        want = Counter(
            (
                os.path.realpath(f.location.file),
                f.location.line,
                f.code,
                editor[f.severity],
            )
            for f in report.findings
        )
        s = lsp(root)
        first = driftspec.files(root)[0]
        open_file(s, first)
        published = []
        rid = s.send(
            "textDocument/hover",
            {
                "textDocument": {"uri": uri(first)},
                "position": {"line": 0, "character": 0},
            },
            request=True,
        )
        s.until(
            lambda m: (
                published.append(m["params"])
                if m.get("method") == "textDocument/publishDiagnostics"
                else None
            )
            or m.get("id") == rid
        )
        got = Counter(
            (
                p["uri"][len("file://") :],
                d["range"]["start"]["line"] + 1,
                d["code"],
                d["severity"],
            )
            for p in published
            for d in p["diagnostics"]
        )
        assert (
            got == want
            and sum(got.values()) == len(report.findings)
            and report.coverage
        )  # coverage there, not published


@pytest.mark.verifies("VER-00380-1")
class TestAFindingOnItsSubject:
    """The editor shows a finding on the entity it is about (REQ-00330-1, DS-488): each diagnostic carries its subject,
    and hover on an entity lists its own problems, wherever they are written."""

    @pytest.fixture
    def ruled(self, tmp_path, lsp):
        # a rule written in a.ds that a class in b.ds breaks: the finding is said where the class is, about the rule
        root = os.path.join(tmp_path, "ruled")
        os.makedirs(root)
        with open(os.path.join(root, "a.ds"), "w") as f:
            f.write(
                "package p {\n  requirement REQ-00001-1 {\n    title: Few boxes\n    status: draft\n  }\n  module m {\n"
                "    rule none {\n      @requirement REQ-00001-1\n      for class c in p@m\n      never c is class\n    }\n  }\n}\n"
            )
        with open(os.path.join(root, "b.ds"), "w") as f:
            f.write("package p {\n  module m {\n    class A { }\n  }\n}\n")
        return root, lsp(root)

    def test_each_diagnostic_carries_the_entity_it_is_about(self, ruled):
        root, s = ruled
        open_file(s, os.path.join(root, "a.ds"))
        said = diagnostics_of(s, os.path.join(root, "b.ds"), nonempty=True)
        broken = next(d for d in said if d["code"] == "E-RULE-BROKEN")
        assert broken["data"] == {"subject": "p@m::none"}

    def test_hover_on_an_entity_lists_a_problem_written_in_another_file(self, ruled):
        root, s = ruled
        path = os.path.join(root, "a.ds")
        open_file(s, path)
        lines = open(path).read().splitlines()
        line = next(i for i, l in enumerate(lines) if "rule none" in l)
        shown = s.call(
            "textDocument/hover",
            {
                "textDocument": {"uri": uri(path)},
                "position": {"line": line, "character": lines[line].index("none") + 1},
            },
        )
        assert "E-RULE-BROKEN" in shown["contents"]["value"]


class TestAWindowsPath:
    """A Windows path or file URI is a file: its drive is not taken for an address's scheme (DS-844)."""

    @pytest.mark.verifies("VER-00788-1")
    def test_is_a_file_and_comes_back_as_the_same_path(self):
        from driftspec.lsp import on_disk, path_of, uri_of

        for path in ("C:/work/a.ds", "C:\\work\\a.ds", "d:\\a b\\shop.ds"):
            assert on_disk(path), path
        assert uri_of("C:\\work\\a b.ds") == "file:///C:/work/a%20b.ds"
        assert on_disk("file:///C:/work/a%20b.ds")
        assert path_of("file:///C:/work/a%20b.ds") in (
            "C:\\work\\a b.ds",
            os.path.realpath("C:\\work\\a b.ds"),
        )
        # what is no file stays no file, and a POSIX path is read as before
        assert not on_disk("untitled:Untitled-1")
        assert path_of("untitled:Untitled-1") == "untitled:Untitled-1"
        assert path_of("file:///tmp/a.ds") == os.path.realpath("/tmp/a.ds")
