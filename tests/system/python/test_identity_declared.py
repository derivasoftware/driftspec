"""The identity gate passes a change only when it is declared (DS-577): the outputs that differ must be exactly the
ones changelog.d/<KEY>.identity names, each with why; an undeclared difference fails it, and so does a declared output
that does not differ. Two stand-in builds of ds answer every command alike but one, so the gate runs in a moment."""

import importlib.util
import pathlib
import stat
import sys

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[3]
spec = importlib.util.spec_from_file_location("identity", ROOT / "tools" / "identity.py")
identity = importlib.util.module_from_spec(spec)
sys.modules["identity"] = identity  # its process pool hands its units by the module's name
spec.loader.exec_module(identity)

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
    return standin(tmp_path, "before", "0 findings"), standin(tmp_path, "after", "1 finding")


def declared(tmp: pathlib.Path, text: str) -> list[str]:
    f = tmp / "DS-0.identity"
    f.write_text(text)
    return ["--declared", str(f)]


class TestIdentityDeclared:
    def test_an_undeclared_difference_fails_and_says_the_line_to_declare_it(self, builds, capsys):
        assert identity.main([*builds, WORKSPACE]) == 1
        out = capsys.readouterr().out
        assert f"DIFFERS, NOT DECLARED: {WORKSPACE} check" in out and f"  {WORKSPACE} check  # <why>" in out

    def test_the_declared_difference_passes(self, builds, tmp_path, capsys):
        assert identity.main([*builds, WORKSPACE, *declared(tmp_path, f"{WORKSPACE} check  # one finding more, on purpose\n")]) == 0
        assert "the differences are the declared ones" in capsys.readouterr().out

    def test_a_declared_output_that_does_not_differ_fails(self, builds, tmp_path, capsys):
        text = f"{WORKSPACE} check  # one finding more\n{WORKSPACE} export  # said to change, and it does not\n"
        assert identity.main([*builds, WORKSPACE, *declared(tmp_path, text)]) == 1
        assert f"DECLARED, DOES NOT DIFFER: {WORKSPACE} export" in capsys.readouterr().out

    def test_a_declaration_says_why_and_comments_are_skipped(self, tmp_path):
        f = tmp_path / "DS-0.identity"
        f.write_text("# a comment\n\nmanual limits  # the page is 0.3's\n")
        assert identity.declarations([f]) == {"manual limits": "the page is 0.3's"}
        f.write_text("manual limits\n")
        with pytest.raises(SystemExit, match="why it is meant to differ"):
            identity.declarations([f])
