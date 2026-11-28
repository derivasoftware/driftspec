#!/usr/bin/env python3
"""The part of driftcore that driftspec's design declares exists in driftcore's own design (DS-601).

driftspec's design declares only the part of driftcore it uses: the types, their public operations and the
failures they say, under `package driftcore`. This check reads both designs with `ds export` and says each entity of that
part that driftcore's design does not declare, or declares as another kind, or whose signature it writes differently,
so the two designs cannot drift apart unnoticed. driftcore is not pinned (cmake/fleet.cmake): the version to compare
with is the one the build took, so its source folder is an argument.

    python3 tools/check_core_surface.py --core <driftcore source> [--ds ds] [--design design]

Exit 0 when every declared entity is in driftcore as declared; 1 with one line per difference otherwise.
"""
from __future__ import annotations

import argparse
import json
import subprocess
import sys
from pathlib import Path

SIGNATURE = ("params", "returns", "fails")  # what a consumer relies on; meanings and comments are driftcore's to word


def entities(ds: str, design: Path) -> dict[str, dict]:
    done = subprocess.run([ds, "export", str(design)], capture_output=True, text=True, check=False)
    if not done.stdout:
        raise SystemExit(f"ds export {design} wrote nothing: {done.stderr.strip()}")
    return {e["id"]: e for e in json.loads(done.stdout)["entities"] if not e.get("expected")}


def differences(declared: dict[str, dict], core: dict[str, dict]) -> list[str]:
    out = []
    for ident, e in sorted(declared.items()):
        if not ident.startswith("driftcore"):
            continue
        where = f"{e['location']['file']}:{e['location']['line']}" if e.get("location") else ident
        theirs = core.get(ident)
        if theirs is None:
            out.append(f"{where}  {ident} is declared here and not in driftcore's design")
        elif theirs["kind"] != e["kind"]:
            out.append(f"{where}  {ident} is a {e['kind']} here and a {theirs['kind']} in driftcore's design")
        else:
            for field in SIGNATURE:
                mine, its = e.get("fields", {}).get(field), theirs.get("fields", {}).get(field)
                if mine != its:
                    out.append(f"{where}  {ident}: {field} is {mine!r} here and {its!r} in driftcore's design")
    return out


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(prog="check_core_surface")
    ap.add_argument("--core", type=Path, required=True, help="driftcore's source folder, the one the build took")
    ap.add_argument("--design", type=Path, default=Path(__file__).resolve().parents[1] / "design")
    ap.add_argument("--ds", default="ds", help="the ds binary that reads both designs")
    args = ap.parse_args(argv)
    declared = entities(args.ds, args.design)
    found = differences(declared, entities(args.ds, args.core / "design"))
    for line in found:
        print(line)
    n = sum(1 for i in declared if i.startswith("driftcore"))
    print(f"{n} entities of driftcore declared · {len(found)} differ from driftcore's design", file=sys.stderr)
    return 1 if found else 0


if __name__ == "__main__":
    raise SystemExit(main())
