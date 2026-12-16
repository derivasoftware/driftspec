#!/usr/bin/env python3
"""A copy of a workspace with every rule's claim flipped, holds to never and never to holds (DS-1201).

Nearly every rule then breaks, so the identity gate and DS-1201's compare of the rule engines read thousands of
breaches, which the repository's workspaces, whose rules hold, never give. Built from today's design at each run, never
kept: a frozen copy would drift from the design it stands for.

    gen_flipped.py <workspace> <to>
"""

import pathlib
import re
import shutil
import sys

RULE = re.compile(r"^(\s*)rule\s+[\w-]+\s*\{\s*$")
CLAIM = re.compile(r"^(\s+)(holds|never)\b")


def flip_text(text: str) -> tuple[str, int]:
    """The text with the keyword of each claim of each rule swapped, and how many were. A claim is a line of a rule's
    block that begins with holds or never; a line of prose elsewhere that begins with the word is left as it is."""
    out, flipped, end = [], 0, None
    for line in text.splitlines(keepends=True):
        if end is None:
            opened = RULE.match(line)
            if opened:
                end = opened.group(1) + "}"
        elif line.rstrip() == end:
            end = None
        else:
            claim = CLAIM.match(line)
            if claim:
                line = (
                    claim.group(1)
                    + ("never" if claim.group(2) == "holds" else "holds")
                    + line[claim.end() :]
                )
                flipped += 1
        out.append(line)
    return "".join(out), flipped


def flip(source: pathlib.Path, to: pathlib.Path) -> int:
    """Copies source to to and flips every claim of every .ds file there; how many were flipped."""
    shutil.copytree(source, to)
    flipped = 0
    for path in sorted(to.rglob("*.ds")):
        text, n = flip_text(path.read_text(encoding="utf-8"))
        if n:
            path.write_text(text, encoding="utf-8")
            flipped += n
    return flipped


if __name__ == "__main__":
    print(flip(pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])), "claims flipped")
