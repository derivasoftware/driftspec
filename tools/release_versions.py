#!/usr/bin/env python3
"""Every place a release names its version says the same one (DS-746, CST-00061-1), before release-assets packages it.

    python3 tools/release_versions.py RELEASE_DIR

The version of the whole tool is grammar/tree-sitter.json's; pyproject.toml names it again, and the sdist and the
wheel carry it in their file names. A release whose manifest was bumped and whose pyproject was not built a 0.2.42
sdist for a 0.3.0 release in the R1 dry run: this refuses that, naming each place and the version it says.
Exits 0 when all agree, 1 otherwise.
"""

from __future__ import annotations

import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SDIST = re.compile(r"^driftspec-(\d+\.\d+\.\d+[^-]*)\.tar\.gz$")
WHEEL = re.compile(r"^driftspec-(\d+\.\d+\.\d+[^-]*)-[^-]+-[^-]+-[^-]+\.whl$")


def project_version(pyproject: str) -> str | None:
    """[project].version, read without tomllib so it runs on any Python 3."""
    section = re.search(r"^\[project\]\s*$(.*?)(?=^\[|\Z)", pyproject, re.M | re.S)
    if not section:
        return None
    m = re.search(r'^version\s*=\s*"([^"]+)"', section.group(1), re.M)
    return m.group(1) if m else None


def versions(root: Path, release: Path) -> dict[str, list[str]]:
    """Each place that names the version, and what it says (a place may name none, or several)."""
    said: dict[str, list[str]] = {}
    manifest = json.loads((root / "grammar/tree-sitter.json").read_text(encoding="utf-8"))
    said["grammar/tree-sitter.json"] = [manifest.get("metadata", {}).get("version", "")]
    v = project_version((root / "pyproject.toml").read_text(encoding="utf-8"))
    said["pyproject.toml"] = [v] if v else []
    names = sorted(p.name for p in release.iterdir()) if release.is_dir() else []
    said["sdist"] = [m.group(1) for n in names if (m := SDIST.match(n))]
    said["wheel"] = sorted({m.group(1) for n in names if (m := WHEEL.match(n))})
    return said


def disagreements(said: dict[str, list[str]]) -> list[str]:
    """What is wrong, one line each; empty when every place names the same single version."""
    wrong = [f"{place} names no version" for place, vs in said.items() if not vs]
    wrong += [f"{place} names several: {', '.join(vs)}" for place, vs in said.items() if len(vs) > 1]
    single = {vs[0] for vs in said.values() if len(vs) == 1}
    if len(single) > 1:
        wrong.append("the places disagree: " + "; ".join(f"{p} {vs[0]}" for p, vs in said.items() if len(vs) == 1))
    return wrong


def main(argv: list[str]) -> int:
    if len(argv) != 2:
        print(__doc__.strip().splitlines()[2].strip(), file=sys.stderr)
        return 2
    said = versions(ROOT, Path(argv[1]))
    for place, vs in said.items():
        print(f"{place}: {', '.join(vs) or '-'}")
    wrong = disagreements(said)
    for line in wrong:
        print(f"release_versions: {line}", file=sys.stderr)
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
