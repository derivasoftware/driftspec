#!/usr/bin/env python3
"""Every output of two ds builds over the same inputs, compared byte for byte (DS-577, B6): a refactor proves it
changed nothing (doc/design-practices.md). stdout, stderr, the exit code and every file a command writes must match;
nothing is normalised.

    python3 tools/identity.py <ds-before> <ds-after> [workspace ...] [--report FILE] [--jobs N]

With no workspace given, the inputs are every workspace of the repository (design, doc/proposals, the examples, the
playground's design and home page and each of its lessons, each corpus of tests/corpus), the probes of
tests/identity/ (DS-396's JSON fidelity), and a 3,200-class workspace tests/identity/gen_synth.py writes for the run,
the large one that runs under a 3 GB scope where systemd-run is there. For each workspace: check (text and --json),
export, every question of query as text and --json (those about one entity over its first identities), an unknown
question, the viewer as html (whole, framed on each diagram, embedded, with a stylesheet, written to a file) and its
scene as json; every diagram in svg, text, cells, ir and layout (and wrapped), the same drawn from its IR written to a
file, an unknown diagram and a render with none. Then every page of the manual, as text and --json, an unknown topic,
--version and each command's --help.

Units run IDENTITY_JOBS (or --jobs, default 2) at a time: each workspace's own outputs one unit, each of its diagrams
another, every unit in its own temporary folder. Prints one line per output that differs, then the count; exits 1 on
any. tools/same.sh runs it.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ProcessPoolExecutor

REPO = pathlib.Path(__file__).resolve().parent.parent
QUESTIONS = ["diagrams", "entities", "relations", "artefacts", "behaviours", "shows", "findings", "coverage", "coupling", "failures"]
SCOPE = ["systemd-run", "--user", "--scope", "-q", "-p", "MemoryMax=3G", "-p", "MemorySwapMax=0"]


def repository_workspaces() -> list[str]:
    out = ["design", "doc/proposals", "examples/hola", "examples/shop", "examples/states", "playground/design", "playground/web/home"]
    for parent in ("playground/lessons", "tests/corpus", "tests/identity"):
        out += sorted(str(p.relative_to(REPO)) for p in (REPO / parent).iterdir() if p.is_dir() and not p.name.startswith("__"))
    return [w for w in out if (REPO / w).is_dir()]


def scoped() -> list[str]:
    """The memory scope a large workspace runs under, where the machine gives one (a CI runner may not)."""
    if not shutil.which("systemd-run"):
        return []
    probe = subprocess.run(SCOPE + ["true"], capture_output=True)
    return SCOPE if probe.returncode == 0 else []


class Gate:
    """The two builds and what was compared, for one unit of work."""

    def __init__(self, before: str, after: str, big: set[str], scope: list[str]) -> None:
        self.before, self.after, self.big, self.scope = before, after, big, scope
        self.compared, self.differ = 0, []

    def run(self, ds: str, args: list[str], ws: str | None = None) -> tuple[int, bytes, bytes]:
        p = subprocess.run((self.scope if ws in self.big else []) + [ds] + args, capture_output=True, cwd=REPO)
        return p.returncode, p.stdout, p.stderr

    def same(self, label: str, args: list[str], ws: str | None = None, files: tuple[str, ...] = ()) -> None:
        """Both builds with the same arguments; `files` are written by the command and compared too."""
        got = []
        for ds in (self.before, self.after):
            for f in files:
                pathlib.Path(f).unlink(missing_ok=True)
            code, out, err = self.run(ds, args, ws)
            got.append((code, out, err, tuple(pathlib.Path(f).read_bytes() if pathlib.Path(f).exists() else None for f in files)))
        self.compared += 1
        if got[0] != got[1]:
            a, b = got
            self.differ.append({"label": label, "exit": [a[0], b[0]], "stdout": [len(a[1]), len(b[1])],
                                "stderr": [a[2][-200:].decode(errors="replace"), b[2][-200:].decode(errors="replace")],
                                "sha": [hashlib.sha1(a[1]).hexdigest()[:12], hashlib.sha1(b[1]).hexdigest()[:12]]})

    def workspace(self, ws: str) -> None:
        with tempfile.TemporaryDirectory() as t:
            tmp = pathlib.Path(t)
            css = tmp / "reader.css"
            css.write_text(":root{--ink:black}</style><script>alert(1)</script>\n")  # a reader's stylesheet that tries to leave its tag
            self.same(f"{ws} check", ["check", ws], ws)
            self.same(f"{ws} check --json", ["check", ws, "--json"], ws)
            self.same(f"{ws} export", ["export", ws], ws)
            self.same(f"{ws} render json", ["render", ws, "-f", "json"], ws)
            self.same(f"{ws} render json -o", ["render", ws, "-f", "json", "-o", str(tmp / "scene.json")], ws, (str(tmp / "scene.json"),))
            self.same(f"{ws} render html", ["render", ws, "-f", "html"], ws)
            self.same(f"{ws} render html embed", ["render", ws, "--embed", "--height", "300"], ws)
            self.same(f"{ws} render html css", ["render", ws, "--css", str(css)], ws)
            self.same(f"{ws} render svg no diagram", ["render", ws, "-f", "svg"], ws)
            self.same(f"{ws} render unknown diagram", ["render", ws, "NO_SUCH_DIAGRAM", "-f", "svg"], ws)
            self.same(f"{ws} render unknown diagram cells", ["render", ws, "NO_SUCH_DIAGRAM", "-f", "cells"], ws)
            for q in QUESTIONS:
                self.same(f"{ws} query {q}", ["query", ws, q], ws)
                self.same(f"{ws} query {q} --json", ["query", ws, q, "--json"], ws)
            self.same(f"{ws} query unknown", ["query", ws, "weather"], ws)
            self.same(f"{ws} query unknown --json", ["query", ws, "weather", "--json"], ws)
            code, listed, _ = self.run(self.before, ["query", ws, "entities", "--json"], ws)
            for s in [a["id"] for a in json.loads(listed or b"[]")][:3] if code == 0 else []:
                self.same(f"{ws} query entities {s} --json", ["query", ws, "entities", s, "--json"], ws)
                for q in ("relations", "artefacts", "behaviours", "failures"):
                    self.same(f"{ws} query {q} {s} --json", ["query", ws, q, s, "--json"], ws)

    def diagram(self, ws: str, d: str) -> None:
        with tempfile.TemporaryDirectory() as t:
            tmp = pathlib.Path(t)
            self.same(f"{ws} query shows {d} --json", ["query", ws, "shows", d, "--json"], ws)
            self.same(f"{ws} {d} html framed", ["render", ws, d, "-f", "html"], ws)
            self.same(f"{ws} {d} -f json", ["render", ws, d, "-f", "json"], ws)
            for f in ("svg", "text", "cells", "ir", "layout"):
                self.same(f"{ws} {d} -f {f}", ["render", ws, d, "-f", f], ws)
            self.same(f"{ws} {d} -f svg -w 480", ["render", ws, d, "-f", "svg", "-w", "480"], ws)
            for f in ("text", "cells", "layout"):
                self.same(f"{ws} {d} -f {f} -w 60", ["render", ws, d, "-f", f, "-w", "60"], ws)
            self.same(f"{ws} {d} -f layout -o", ["render", ws, d, "-f", "layout", "-o", str(tmp / "layout.json")], ws, (str(tmp / "layout.json"),))
            code, ir, _ = self.run(self.before, ["render", ws, d, "-f", "ir"], ws)
            if code == 0 and ir:
                doc = tmp / "diagram.ir.json"
                doc.write_bytes(ir)
                for f in ("svg", "text", "cells", "ir", "layout", "html", "json"):
                    self.same(f"{ws} {d} from its IR -f {f}", ["render", str(doc), "-f", f])
                self.same(f"{ws} {d} from its IR -f cells -w 40", ["render", str(doc), "-f", "cells", "-w", "40"])

    def tool(self) -> int:
        """What no workspace holds: the manual, the version, the help of each command, bad usage. The manual's topics."""
        with tempfile.TemporaryDirectory() as tmp:
            self.same("render nothing", ["render", str(pathlib.Path(tmp) / "missing"), "-f", "svg"])
            _, index, _ = self.run(self.before, ["manual", "--json"])
            topics = json.loads(index or b"{}").get("topics", [])
            self.same("manual", ["manual"])
            self.same("manual --json", ["manual", "--json"])
            for t in topics:
                self.same(f"manual {t}", ["manual", t])
                self.same(f"manual {t} --json", ["manual", t, "--json"])
            self.same("manual no such topic", ["manual", "no-such-topic"])
            self.same("manual no such topic --json", ["manual", "no-such-topic", "--json"])
            self.same("--version", ["--version"])
            self.same("--help", ["--help"])
            self.same("no command", [])
            for c in ("check", "export", "render", "query", "manual"):
                self.same(f"{c} --help", [c, "--help"])
            self.same("render bad format", ["render", "examples/hola", "-f", "yaml"])
        return len(topics)


def diagrams_of(gate: Gate, ws: str) -> list[str]:
    code, listed, _ = gate.run(gate.before, ["query", ws, "diagrams", "--json"], ws)
    return [d["id"].split("diagram:", 1)[-1] for d in json.loads(listed or b"[]")] if code == 0 else []


def unit(arg: tuple) -> tuple[str, str | None, int, list]:
    before, after, big, scope, ws, d = arg
    gate = Gate(before, after, big, scope)
    gate.workspace(ws) if d is None else gate.diagram(ws, d)
    return ws, d, gate.compared, gate.differ


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("before")
    ap.add_argument("after")
    ap.add_argument("workspaces", nargs="*", help="the workspaces to compare (default: every input above)")
    ap.add_argument("--report", type=pathlib.Path, help="the comparison as JSON: what was compared and what differs")
    ap.add_argument("--jobs", type=int, default=int(os.environ.get("IDENTITY_JOBS", "2")))
    args = ap.parse_args(argv)
    before, after = (str(pathlib.Path(p).resolve()) for p in (args.before, args.after))
    scope = scoped()
    with tempfile.TemporaryDirectory() as made:
        workspaces, big = list(args.workspaces), set()
        if not workspaces:
            synth = pathlib.Path(made)  # the large workspace, written for the run, never kept
            subprocess.run([sys.executable, "-I", str(REPO / "tests/identity/gen_synth.py"), str(synth)], check=True,
                           env={**os.environ, "SYNTH_SIZES": "3200", "SYNTH_SHAPES": "sparse"}, capture_output=True)
            big = {str(synth / "sparse-3200")}
            workspaces = sorted(big) + repository_workspaces()
        gate = Gate(before, after, big, scope)
        counts: dict[str, dict[str, int]] = {}
        compared, differ = 0, []

        def take(result: tuple) -> None:
            nonlocal compared
            ws, d, n, dif = result
            compared += n
            differ.extend(dif)
            c = counts.setdefault(ws, {"diagrams": 0, "outputs": 0})
            c["outputs"] += n
            c["diagrams"] += 1 if d is not None else 0
            for x in dif:
                print("DIFFERS:", x["label"], flush=True)

        for ws in [w for w in workspaces if w in big]:  # one at a time, under their scope, first
            take(unit((before, after, big, scope, ws, None)))
            for d in diagrams_of(gate, ws):
                take(unit((before, after, big, scope, ws, d)))
        small = [w for w in workspaces if w not in big]
        units = [(before, after, big, scope, w, None) for w in small]
        units += [(before, after, big, scope, w, d) for w in small for d in diagrams_of(gate, w)]
        with ProcessPoolExecutor(max(1, args.jobs)) as pool:
            for result in pool.map(unit, units):
                take(result)
        topics = gate.tool() if not args.workspaces else 0
        compared += gate.compared
        differ += gate.differ
        for x in gate.differ:
            print("DIFFERS:", x["label"], flush=True)
    if args.report:
        args.report.write_text(json.dumps({"before": before, "after": after, "workspaces": len(workspaces), "compared": compared,
                                           "differ": differ, "manual_topics": topics, "per_workspace": counts}, indent=1))
    print(f"{len(workspaces)} workspaces, {compared} outputs compared, {len(differ)} differ")
    return 1 if differ else 0


if __name__ == "__main__":
    raise SystemExit(main())
