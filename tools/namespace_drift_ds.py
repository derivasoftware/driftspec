#!/usr/bin/env python3
"""N1 (DS-579): driftspec's code moves to the namespace drift::ds, beside driftcore's drift::core, and its design
follows so that argos still meets each designed entity with its code.

    python3 tools/namespace_drift_ds.py [--check]

Re-applies on whatever main is: every step looks for what it changes and leaves what is already changed, so a second
run changes nothing (--check says what a run would change and exits 1 if anything). After it, run
`pre-commit run --all-files` (clang-format re-wraps the lines the longer names lengthen).

The code (src, include, tests, app with ds, theme and wasm, the Python binding, and the sources CMakeLists.txt
generates):
- include/ds/ moves to include/drift/ds/, and every #include "ds/..." follows; tests/unit/ds/ and tests/integration/ds/
  move to tests/unit/drift/ds/ and tests/integration/drift/ds/ (argos reads a unit test's folder as the namespace it
  covers), and every path naming them follows (the design's verifications, the tests, CMakeLists.txt, the tools);
- each `namespace ds {` opens inside `namespace drift {`, and each `}  // namespace ds` closes it;
- a name qualified from the top, `ds::...`, becomes `drift::ds::...` (in code, never in a string or a comment).
src/ds/ keeps its place: the plan moves the headers, which are the package's face.

The design must follow (the plan leaves it to the Owner unless it must; it must): argos names a designed entity by its
innermost box and the modules below it (`driftcore@drift@core::emit::ISink` is drift.core.emit.ISink), so with the
code in drift::ds the box is `drift` and `ds` its module, as driftcore's design writes `core`:
- `package driftspec@ds { ... }` becomes `package driftspec@drift { module ds { ... } }`, and the HLD's
  `package ds` inside `package driftspec` becomes `package drift { module ds { ... } }`;
- every identity follows: `driftspec@ds@model::Model` is `driftspec@drift@ds::model::Model`, a package-level
  `driftspec@ds@a-rule` is `driftspec@drift@ds::a-rule`, and the box `driftspec@ds` is `driftspec@drift@ds`;
  in the design, the tests that name its identities (C++, Python and the viewer's TypeScript), the sources and
  the tools.
Left as they are: workspaces of their own that only read like driftspec's (tests/corpus, the golden workspaces of
tests/system/python/golden and the questions test_golden.py asks of them, the playground's other lessons and
workspaces, doc/proposals, examples); the playground's own design and a lesson that walks driftspec's design follow, and the history (CHANGELOG.md, changelog.d).
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CODE = ("src/", "include/", "tests/", "app/", "python/")
LEFT = ("tests/corpus/", "tests/system/python/golden/", "playground/", "doc/proposals/", "examples/", "changelog.d/",
        "tests/system/python/test_golden.py")  # its questions are about the golden copy of the design, which stays

INCLUDE = re.compile(r'^(\s*#\s*include\s+")ds/', re.M)
OPEN = re.compile(r"^namespace ds \{$", re.M)
CLOSE = re.compile(r"^\}  // namespace ds$", re.M)
QUALIFIED = re.compile(r"(?<![\w:])ds::")
ID_AT = re.compile(r"(?<![\w@-])driftspec@ds@")  # an identity below the box
ID_BOX = re.compile(r"(?<![\w@-])driftspec@ds(?![\w@:-])")  # the box itself


def tracked(*patterns: str) -> list[str]:
    out = subprocess.run(["git", "-C", str(ROOT), "ls-files", *patterns], capture_output=True, text=True, check=True)
    return [f for f in out.stdout.split() if not f.startswith(LEFT)]


def segments(text: str):
    """(is_code, piece) over C++ text: code, or a string, character, raw string or comment kept as it is."""
    i, n, start = 0, len(text), 0
    while i < n:
        if text.startswith("//", i):
            j = text.find("\n", i)
            j = n if j < 0 else j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
        elif text.startswith('R"', i) and (i == 0 or not (text[i - 1].isalnum() or text[i - 1] == "_")):
            k = text.find("(", i)
            delim = text[i + 2 : k]
            j = text.find(")" + delim + '"', k)
            j = n if j < 0 else j + len(delim) + 2
        elif text[i] in "\"'":
            q, j = text[i], i + 1
            while j < n and text[j] != q:
                j += 2 if text[j] == "\\" else 1
            j += 1
        else:
            i += 1
            continue
        if start < i:
            yield True, text[start:i]
        yield False, text[i:j]
        start = i = j
    if start < n:
        yield True, text[start:]


# the folders that mirror the namespace move with it: the headers, and the tests, whose folder argos's gtest reader
# reads as the namespace a unit test covers (tests/unit/<ns>/test_*.cpp), as driftcore's tests/unit/drift/core
MOVES = (("include/ds/", "include/drift/ds/"), ("tests/unit/ds/", "tests/unit/drift/ds/"),
         ("tests/integration/ds/", "tests/integration/drift/ds/"))


def paths(text: str) -> str:
    for old, new in MOVES[1:]:
        text = re.sub(r"(?<![\w-])" + re.escape(old), new, text)
    return re.sub(r"(?<![\w-])include/ds/", "include/drift/ds/", text)


def identities(text: str) -> str:
    return paths(ID_BOX.sub("driftspec@drift@ds", ID_AT.sub("driftspec@drift@ds::", text)))


def cpp(text: str) -> str:
    text = INCLUDE.sub(r"\1drift/ds/", text)
    if not re.search(r"^namespace drift \{\nnamespace ds \{$", text, re.M):
        text = OPEN.sub("namespace drift {\nnamespace ds {", text)
        text = CLOSE.sub("}  // namespace ds\n}  // namespace drift", text)
    text = "".join(QUALIFIED.sub("drift::ds::", p) if code else p for code, p in segments(text))
    return identities(text)


def cmake(text: str) -> str:
    """the sources CMakeLists.txt writes: their include, their namespace, as C++ string literals; and the test folders
    it names by pattern (the command line's tests link ds_app) and in the example of how a test is named"""
    text = text.replace('"/tests/${level}/ds/app$"', '"/tests/${level}/drift/ds/app$"')
    text = text.replace("-> test_unit_ds_model.", "-> test_unit_drift_ds_model.")
    text = text.replace('#include \\"ds/', '#include \\"drift/ds/')
    if "namespace drift {\\nnamespace ds {" not in text:
        text = text.replace("namespace ds {\\n", "namespace drift {\\nnamespace ds {\\n")
        text = text.replace("}  // namespace ds\\n", "}  // namespace ds\\n}  // namespace drift\\n")
    return text


def design(path: str, text: str) -> str:
    lines = text.split("\n")
    out, closing = [], set()
    for i, line in enumerate(lines):
        if line == "package driftspec@ds {":
            out.append("package driftspec@drift {")
            out.append("module ds {")
            closing.add(next(j for j in range(i + 1, len(lines)) if re.match(r"^\}\s*(//.*)?$", lines[j])))
        elif path.endswith("hld.ds") and re.match(r"^  package ds \{", line):
            out.append("  package drift {")
            out.append("  module ds {" + line[len("  package ds {") :])
            closing.add(next(j for j in range(i + 1, len(lines)) if re.match(r"^  \}\s*(//.*)?$", lines[j])))
        elif i in closing:
            out.append(line[: len(line) - len(line.lstrip())] + "}")
            out.append(line)
        else:
            out.append(line)
    return identities("\n".join(out))


def plan() -> dict[str, str]:
    """every file the move changes, by its path after the move, with its new text"""
    changed: dict[str, str] = {}
    for f in tracked("*.cpp", "*.hpp", "*.h"):
        if not f.startswith(CODE):
            continue
        old = (ROOT / f).read_text(encoding="utf-8")
        new = cpp(old)
        target = next((n + f[len(o) :] for o, n in MOVES if f.startswith(o)), f)
        if new != old or target != f:
            changed[target] = new
    for f in tracked("*.py", "*.ts", "*.js", "*.mjs"):
        if f.startswith(("tests/", "tools/", "python/")) and f != "tools/namespace_drift_ds.py":
            old = (ROOT / f).read_text(encoding="utf-8")
            new = identities(old)
            target = next((n + f[len(o) :] for o, n in MOVES if f.startswith(o)), f)
            if new != old or target != f:
                changed[target] = new
    # the playground's design is one of driftspec's packages, and a lesson that walks driftspec's design names its
    # identities: both follow (the other lessons and workspaces of the playground are their own)
    for f in subprocess.run(["git", "-C", str(ROOT), "ls-files", "playground/design", "playground/lessons"], capture_output=True, text=True, check=True).stdout.split():
        if f.endswith((".ds", ".json")):
            old = (ROOT / f).read_text(encoding="utf-8")
            new = identities(old)
            if new != old:
                changed[f] = new
    for f in tracked("design/*.ds", "design/**/*.ds"):
        old = (ROOT / f).read_text(encoding="utf-8")
        new = design(f, old) if "package driftspec@drift {" not in old else identities(old)
        if new != old:
            changed[f] = new
    for f in ["CMakeLists.txt", *tracked("README.md", "doc/*.md", "doc/**/*.md")]:
        old = (ROOT / f).read_text(encoding="utf-8")
        new = cmake(old) if f == "CMakeLists.txt" else old
        new = identities(new)
        if new != old:
            changed[f] = new
    return changed


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--check", action="store_true", help="say what a run would change; exit 1 if anything")
    args = ap.parse_args(argv)
    changed = plan()
    moves = [old for old, _ in MOVES if (ROOT / old).is_dir()]
    if args.check:
        for f in sorted(changed):
            print(f)
        print(f"{len(changed)} files would change, {len(moves)} folders move", file=sys.stderr)
        return 1 if changed or moves else 0
    for old, new in MOVES:
        if (ROOT / old).is_dir():
            (ROOT / new).parent.mkdir(parents=True, exist_ok=True)
            subprocess.run(["git", "-C", str(ROOT), "mv", old.rstrip("/"), new.rstrip("/")], check=True)
    for f, text in changed.items():
        (ROOT / f).parent.mkdir(parents=True, exist_ok=True)
        (ROOT / f).write_text(text, encoding="utf-8")
    print(f"{len(changed)} files changed, {len(moves)} folders moved (include, tests/unit, tests/integration)", file=sys.stderr)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
