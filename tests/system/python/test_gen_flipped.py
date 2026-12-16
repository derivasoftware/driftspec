"""The flipped design the identity gate reads (DS-1201): built from today's design, every rule's claim flipped, so it
can never go silently empty. ds itself is the judge: what ds export reads as a rule's holds is its never once flipped,
and the other way round, for every rule of design, with holds and never both among them."""

import importlib.util
import json
import os
import pathlib
import subprocess

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[3]
spec = importlib.util.spec_from_file_location(
    "gen_flipped", ROOT / "tests" / "identity" / "gen_flipped.py"
)
gen_flipped = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gen_flipped)


def claims(ds: str, workspace: pathlib.Path) -> dict[str, tuple[str, str]]:
    """Every rule ds exports from the workspace by identity, with its claim's keyword and text."""
    out: dict[str, tuple[str, str]] = {}

    def walk(x: object) -> None:
        if isinstance(x, dict):
            if x.get("kind") == "rule":
                fields = x.get("fields", {})
                for keyword in ("holds", "never"):
                    if keyword in fields:
                        out[x["id"]] = (keyword, fields[keyword])
            for v in x.values():
                walk(v)
        elif isinstance(x, list):
            for v in x:
                walk(v)

    walk(
        json.loads(
            subprocess.run(
                [ds, "export", str(workspace)],
                capture_output=True,
                text=True,
                check=True,
            ).stdout
        )
    )
    return out


@pytest.mark.skipif(not os.environ.get("DS"), reason="DS names no ds to run")
def test_every_rule_of_design_has_its_claim_flipped(tmp_path: pathlib.Path) -> None:
    ds = os.environ["DS"]
    before = claims(ds, ROOT / "design")
    flipped = gen_flipped.flip(ROOT / "design", tmp_path / "flipped-design")
    after = claims(ds, tmp_path / "flipped-design")
    assert {k for k, _ in before.values()} == {
        "holds",
        "never",
    }, "design writes no holds or no never: nothing to flip"
    assert after.keys() == before.keys()
    swap = {"holds": "never", "never": "holds"}
    for rule, (keyword, text) in before.items():
        assert after[rule] == (swap[keyword], text), rule
    assert flipped == len(before)


def test_only_a_rules_claims_are_flipped() -> None:
    text = (
        "  requirement REQ-1 {\n    text:\n      never written, and it\n      holds as prose\n  }\n"
        "  rule r {\n    for class c\n    holds c is class\n    neverland: x\n  }\n"
        "  rule s {\n    never c is class\n  }\n"
    )
    out, n = gen_flipped.flip_text(text)
    assert n == 2
    assert "      never written, and it\n      holds as prose\n" in out
    assert "    never c is class\n    neverland: x\n" in out
    assert "  rule s {\n    holds c is class\n  }\n" in out
