"""ds's metamodel marks equal its own domain's (DS-1098, the Owner's decision 3 of 2026-12-11; DS-1190).

The driftspec domain (domains/driftspec, ds's own since DS-1190) marks the relations ds makes from what is written
(derived) and the kinds that know their children by their place (ordered). tools/regenerate.py writes those marks as
dd facts reads the domain (tests/fixtures/domain/marks.txt, a generated file the regenerate job holds byte for byte);
this test holds ds's export to them, so ds changing a mark, or the domain changing one, fails ds's own merge request.

It runs the ds that DS names (CI's golden job: the one cpp-test built), and is skipped without DS.
"""

from __future__ import annotations

import json
import os
import pathlib
import subprocess
import tempfile

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[3]
MARKS = ROOT / "tests" / "fixtures" / "domain" / "marks.txt"


def domain_marks() -> tuple[set[str], set[str]]:
    """The relations the domain marks derived and the kinds whose children it orders, from the generated file."""
    derived, ordered = set(), set()
    for line in MARKS.read_text(encoding="utf-8").splitlines():
        if line.startswith("#") or not line.strip():
            continue
        mark, name = line.split(" ", 1)
        (derived if mark == "derived" else ordered).add(name)
    return derived, ordered


def marks(metamodel: dict) -> tuple[set[str], set[str]]:
    """The relations marked derived and the kinds marked ordered."""
    derived = {r["kind"] for r in metamodel["relations"] if r["derived"]}
    ordered = {k["kind"] for k in metamodel["kinds"] if k["ordered"]}
    return derived, ordered


def exported(ds: str) -> dict:
    """ds's own metamodel, from the export of a one-file workspace (the marks do not depend on it)."""
    with tempfile.TemporaryDirectory() as tmp:
        (pathlib.Path(tmp) / "one.ds").write_text("package p {\n}\n", encoding="utf-8")
        out = subprocess.run(
            [ds, "export", tmp], capture_output=True, text=True, check=True
        )
        return json.loads(out.stdout)["metamodel"]


def test_ds_marks_equal_its_domains():
    ds = os.environ.get("DS")
    if not ds:
        pytest.skip(
            "no ds named (DS): the golden job runs it with the ds cpp-test built"
        )
    ds_derived, ds_ordered = marks(exported(ds))
    dd_derived, dd_ordered = domain_marks()
    what = (
        "ds's metamodel marks and its domain's differ: mark the domain's ref (derived) or contains ref (ordered) in "
        "domains/driftspec as ds does, then tools/regenerate.py --write"
    )
    assert (ds_derived, ds_ordered) == (dd_derived, dd_ordered), (
        f"{what}. derived only in ds: {sorted(ds_derived - dd_derived)}, only in the domain: "
        f"{sorted(dd_derived - ds_derived)}; ordered only in ds: {sorted(ds_ordered - dd_ordered)}, only in the "
        f"domain: {sorted(dd_ordered - ds_ordered)}"
    )
