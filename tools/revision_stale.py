"""Each approved artefact a merge request changes under its own revision (DS-1100, CST-01620-1).

W-REVISION-STALE comes only from a comparison of two versions of the design (ds delta changes, DS-1099), so nobody sees
it unless something runs that comparison on every merge request. This does, for CI's revision-stale job:

    python3 tools/revision_stale.py <ds> <base> [--head REF] [--design DIR] [--report FILE]

takes the design folder (design/ by default) as committed at <base> (the merge request's merge-base) and at --head
(HEAD by default), each by git archive, so nothing the job left in the checkout is read; runs `<ds> delta changes`
between them with the merge request's own ds; and prints each W-REVISION-STALE with its place in the head's design:
the artefact, what changed, the revision to write. --report writes the findings as JSON.

Exit 0 when there is none, 1 when there is at least one (CI shows it, allow_failure first: the Owner decides when it
blocks), 2 when the comparison cannot be made (a ref git does not know, a ds that fails or does not answer JSON).
"""

from __future__ import annotations

import argparse
import json
import pathlib
import subprocess
import sys
import tempfile

CODE = "W-REVISION-STALE"


class RevisionStale:
    """The comparison of one design folder between two commits, and the W-REVISION-STALE it finds."""

    def __init__(self, ds: str, base: str, head: str, design: str) -> None:
        self._ds = ds
        self._base = base
        self._head = head
        self._design = design.rstrip("/")

    def findings(self) -> list[dict]:
        """Each W-REVISION-STALE of the head against the base, its file named as in the repository."""
        with tempfile.TemporaryDirectory() as tmp:
            root = pathlib.Path(tmp)
            before = self._extract(self._base, root / "before")
            after = self._extract(self._head, root / "after")
            run = subprocess.run(
                [self._ds, "delta", "changes", str(before), str(after)],
                capture_output=True,
                text=True,
                check=False,
            )
            if run.returncode != 0:
                raise RevisionStale.Unmade(
                    f"ds delta changes exited {run.returncode}: {run.stderr.strip()}"
                )
            try:
                document = json.loads(run.stdout)
            except json.JSONDecodeError as e:
                raise RevisionStale.Unmade(
                    f"ds delta changes did not answer JSON: {e}"
                ) from None
            found = [f for f in document.get("findings", []) if f.get("code") == CODE]
            for finding in found:
                location = finding.get("location") or {}
                location["file"] = self._in_repository(
                    str(location.get("file", "")), after
                )
            return found

    def _extract(self, ref: str, into: pathlib.Path) -> pathlib.Path:
        """The design folder as committed at *ref*, written under *into*."""
        into.mkdir(parents=True)
        archive = subprocess.run(
            ["git", "archive", "--format=tar", ref, "--", self._design],
            capture_output=True,
            check=False,
        )
        if archive.returncode != 0:
            raise RevisionStale.Unmade(
                f"git archive {ref} -- {self._design}: {archive.stderr.decode(errors='replace').strip()}"
            )
        subprocess.run(["tar", "-x", "-C", str(into)], input=archive.stdout, check=True)
        return into / self._design

    def _in_repository(self, file: str, after: pathlib.Path) -> str:
        """*file*, written under the head's extracted folder, as the repository names it."""
        try:
            return str(
                pathlib.Path(self._design)
                / pathlib.Path(file).resolve().relative_to(after.resolve())
            )
        except ValueError:
            return file

    @staticmethod
    def line(finding: dict) -> str:
        """One finding as the job prints it: file:line, the code and what to do."""
        location = finding.get("location") or {}
        where = f"{location.get('file', '?')}:{location.get('line', '?')}"
        return f"{where}  {finding.get('code', CODE)}  {finding.get('message', '')}"

    class Unmade(Exception):
        """The comparison could not be made."""


class Job:
    """The command line CI's revision-stale job runs."""

    @staticmethod
    def main(argv: list[str]) -> int:
        parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
        parser.add_argument(
            "ds", help="the ds to compare with: the merge request's own"
        )
        parser.add_argument(
            "base", help="the commit before: the merge request's merge-base"
        )
        parser.add_argument(
            "--head", default="HEAD", help="the commit after (default HEAD)"
        )
        parser.add_argument(
            "--design", default="design", help="the design folder (default design)"
        )
        parser.add_argument("--report", help="write the findings to this file as JSON")
        args = parser.parse_args(argv)
        try:
            found = RevisionStale(args.ds, args.base, args.head, args.design).findings()
        except RevisionStale.Unmade as e:
            print(
                f"revision-stale: the comparison could not be made: {e}",
                file=sys.stderr,
            )
            return 2
        if args.report:
            pathlib.Path(args.report).write_text(
                json.dumps(found, indent=1) + "\n", encoding="utf-8"
            )
        for finding in found:
            print(RevisionStale.line(finding))
        if not found:
            print(
                f"revision-stale: no approved artefact in {args.design}/ changed under its revision ({args.base[:12]}..{args.head})"
            )
            return 0
        print(
            f"revision-stale: {len(found)} approved artefact(s) changed under their revision: write each as its next "
            "revision and remove the old one in the same commit"
        )
        return 1


if __name__ == "__main__":
    sys.exit(Job.main(sys.argv[1:]))
