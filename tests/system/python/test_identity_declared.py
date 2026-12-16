"""The identity gate passes a change only when it is declared (DS-577): the outputs that differ must be exactly the
ones identity.d/<KEY>.identity names, each with why; an undeclared difference fails it, and so does a declared output
that does not differ. Two stand-in builds of ds answer every command alike but one, so the gate runs in a moment."""

import importlib.util
import pathlib
import stat
import sys

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[3]
spec = importlib.util.spec_from_file_location(
    "identity", ROOT / "tools" / "identity.py"
)
identity = importlib.util.module_from_spec(spec)
sys.modules["identity"] = identity
spec.loader.exec_module(identity)


@pytest.fixture(autouse=True)
def tools_first(monkeypatch: pytest.MonkeyPatch) -> None:
    """Its process pool hands each unit by the module's name. A forked worker finds the module this process registered;
    a worker started afresh (forkserver, Python 3.14's default, or spawn) imports it by that name on the path this
    process hands it when the pool starts, where tests/identity/ is a folder of the same name: tools/ goes first for
    each test, and only for it, so the name finds the tool (DS-1124)."""
    monkeypatch.syspath_prepend(str(ROOT / "tools"))


WORKSPACE = "examples/hola"
STANDIN = """#!/usr/bin/env python3
import sys
args = sys.argv[1:]
if args[:2] == ["query", "{ws}"] and args[2:3] in (["entities"], ["diagrams"]) and "--json" in args:
    print("[]")
elif args == ["check", "{ws}"]:
    print("{report}")
else:
    print("the same for every build: " + " ".join(args))
"""


def standin(tmp: pathlib.Path, name: str, report: str) -> str:
    path = tmp / name
    path.write_text(STANDIN.format(ws=WORKSPACE, report=report))
    path.chmod(path.stat().st_mode | stat.S_IXUSR)
    return str(path)


@pytest.fixture
def builds(tmp_path: pathlib.Path) -> tuple[str, str]:
    return standin(tmp_path, "before", "0 findings"), standin(
        tmp_path, "after", "1 finding"
    )


def declared(tmp: pathlib.Path, text: str) -> list[str]:
    f = tmp / "DS-0.identity"
    f.write_text(text)
    return ["--declared", str(f)]


class TestIdentityDeclared:
    def test_an_undeclared_difference_fails_and_says_the_line_to_declare_it(
        self, builds, capsys
    ):
        assert identity.main([*builds, WORKSPACE]) == 1
        out = capsys.readouterr().out
        assert (
            f"DIFFERS, NOT DECLARED: {WORKSPACE} check" in out
            and f"  {WORKSPACE} check  # <why>" in out
        )

    def test_the_declared_difference_passes(self, builds, tmp_path, capsys):
        assert (
            identity.main(
                [
                    *builds,
                    WORKSPACE,
                    *declared(
                        tmp_path, f"{WORKSPACE} check  # one finding more, on purpose\n"
                    ),
                ]
            )
            == 0
        )
        assert "the differences are the declared ones" in capsys.readouterr().out

    def test_a_declared_output_that_does_not_differ_fails(
        self, builds, tmp_path, capsys
    ):
        text = f"{WORKSPACE} check  # one finding more\n{WORKSPACE} export  # said to change, and it does not\n"
        assert identity.main([*builds, WORKSPACE, *declared(tmp_path, text)]) == 1
        assert (
            f"DECLARED, DOES NOT DIFFER: {WORKSPACE} export" in capsys.readouterr().out
        )

    def test_a_declaration_says_why_and_comments_are_skipped(self, tmp_path):
        f = tmp_path / "DS-0.identity"
        f.write_text("# a comment\n\nmanual limits  # the page is 0.3's\n")
        assert identity.declarations([f]) == {"manual limits": "the page is 0.3's"}
        f.write_text("manual limits\n")
        with pytest.raises(SystemExit, match="why it is meant to differ"):
            identity.declarations([f])


class TestTheOrderUnitsRunIn:
    """The slowest units run first (DS-882): the generated workspace's, then design's, beside the others in the pool,
    where the generated one ran alone before any other began; the report keeps the order it is written in."""

    def test_the_large_workspace_runs_first_then_design_then_the_rest_as_written(self):
        written = [
            "generated",
            "generated",
            "examples/hola",
            "design",
            "tests/corpus/cut",
            "design",
            "examples/hola",
        ]
        run = identity.slowest_first(written, ["generated"])
        assert [written[i] for i in run] == [
            "generated",
            "generated",
            "design",
            "design",
            "examples/hola",
            "tests/corpus/cut",
            "examples/hola",
        ]
        assert sorted(run) == list(range(len(written)))  # every unit runs, once

    def test_with_no_large_workspace_design_runs_first(self):
        assert identity.slowest_first(["a", "design", "b"], []) == [1, 0, 2]
