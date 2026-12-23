"""ds's manual states the language's whole syntax, made from the grammar ds parses with (DS-177, SREQ-01560-1).

tools/syntax.py writes doc/manual/07-syntax.md from grammar/src/grammar.json; ds embeds it as `ds manual syntax`.
These tests hold the page to the grammar, so a grammar change that does not regenerate the page fails here, and hold
ds to the page. The ds is the one DS names (CI's python job); without it the tests on ds are skipped.
"""

from __future__ import annotations

import json
import os
import pathlib
import re
import subprocess
import sys

import pytest

__verifies__ = ("SVER-01561-1",)

ROOT = pathlib.Path(__file__).resolve().parents[3]
PAGE = ROOT / "doc/manual/07-syntax.md"
GRAMMAR = ROOT / "grammar/src/grammar.json"


def ds(*args: str) -> str:
    binary = os.environ.get("DS")
    if not binary:
        pytest.skip("no ds named (DS): CI's python job runs it with the ds it built")
    return subprocess.run(
        [binary, *args], capture_output=True, text=True, check=True
    ).stdout


def test_the_syntax_page_is_what_the_grammar_makes():
    done = subprocess.run(
        [sys.executable, str(ROOT / "tools/syntax.py"), "--check"],
        capture_output=True,
        text=True,
    )
    assert done.returncode == 0, done.stderr


def test_every_rule_of_the_grammar_is_one_production_of_the_page():
    rules = json.loads(GRAMMAR.read_text(encoding="utf-8"))["rules"]
    written = re.findall(
        r"^(\w+) ::= ", PAGE.read_text(encoding="utf-8"), flags=re.MULTILINE
    )
    assert sorted(written) == sorted(rule.lstrip("_") for rule in rules)


def test_ds_manual_syntax_prints_the_page_and_the_index_lists_it():
    assert ds("manual", "syntax") == PAGE.read_text(encoding="utf-8")
    assert re.search(r"^  .*\bsyntax\b", ds("manual"), flags=re.MULTILINE)


def test_the_skill_points_at_the_syntax():
    assert "ds manual syntax" in ds("skill", "print")
