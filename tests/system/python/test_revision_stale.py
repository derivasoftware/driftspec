"""CI's revision-stale job (DS-1100, CST-01620-1): the design as committed at a merge request's base and at its head,
compared by ds delta changes, and each W-REVISION-STALE shown with its place in the repository and the revision to write.

A stand-in ds answers what the real one would, so the tool's own work is checked in a moment; one test runs the real
ds when DS names it, as the python job does, over a design whose approved requirement is reworded."""

import importlib.util
import json
import os
import pathlib
import stat
import subprocess
import sys

import pytest

__verifies__ = ("VER-01620-1",)

ROOT = pathlib.Path(__file__).resolve().parents[3]
spec = importlib.util.spec_from_file_location(
    "revision_stale", ROOT / "tools" / "revision_stale.py"
)
revision_stale = importlib.util.module_from_spec(spec)
sys.modules["revision_stale"] = revision_stale
spec.loader.exec_module(revision_stale)
Job = revision_stale.Job

STANDIN = """#!/usr/bin/env python3
import json, pathlib, sys
args = sys.argv[1:]
assert args[:2] == ["delta", "changes"], args
before, after = pathlib.Path(args[2]), pathlib.Path(args[3])
findings = {findings}
if findings == "each file seen":
    findings = [{{"code": "W-REVISION-STALE", "message": "seen", "location": {{"file": p.name, "line": 1}}}}
                for p in sorted(after.rglob("*.ds"))]
print(json.dumps({{"changes": {{}}, "findings": [
    dict(f, location=dict(file=str(after / f["location"]["file"]), line=f["location"]["line"])) for f in findings
]}}))
sys.exit({code})
"""

STALE = {
    "code": "W-REVISION-STALE",
    "message": "REQ-00001-1 was approved and its text changed under the same revision; write it as REQ-00001-2 "
    "and remove REQ-00001-1 in the same commit",
    "location": {"file": "shop.ds", "line": 3},
}
OTHER = {
    "code": "W-SOMETHING-ELSE",
    "message": "not this job's",
    "location": {"file": "shop.ds", "line": 9},
}


def standin(tmp: pathlib.Path, findings: list[dict] | str, code: int = 0) -> str:
    path = tmp / "ds-standin"
    path.write_text(STANDIN.format(findings=repr(findings), code=code))
    path.chmod(path.stat().st_mode | stat.S_IXUSR)
    return str(path)


def git(repo: pathlib.Path, *args: str) -> str:
    return subprocess.run(
        ["git", *args], cwd=repo, check=True, capture_output=True, text=True
    ).stdout.strip()


def design(text: str, status: str = "approved") -> str:
    return (
        "package shop {\n  module store {\n"
        f"    requirement REQ-00001-1 {{\n      status: {status}\n      title: The cart shall total its lines\n"
        f"      text: {text}\n    }}\n"
        "    class Cart {\n      @requirement REQ-00001-1\n      + total() -> int\n    }\n  }\n}\n"
    )


@pytest.fixture
def repo(tmp_path: pathlib.Path, monkeypatch: pytest.MonkeyPatch) -> pathlib.Path:
    """A repository whose design/ holds one file at two commits: base, then head."""
    root = tmp_path / "repo"
    (root / "design").mkdir(parents=True)
    git(root, "init", "-q", "-b", "main")
    git(root, "config", "user.email", "t@example.org")
    git(root, "config", "user.name", "t")
    (root / "design" / "shop.ds").write_text(design("in euros"))
    git(root, "add", ".")
    git(root, "commit", "-q", "-m", "base")
    git(root, "tag", "base")
    (root / "design" / "shop.ds").write_text(design("in cents"))
    git(root, "commit", "-q", "-am", "head")
    monkeypatch.chdir(root)
    return root


class TestRevisionStale:
    def test_each_finding_is_printed_with_its_place_in_the_repository_and_the_job_fails(
        self, repo, tmp_path, capsys
    ):
        assert Job.main([standin(tmp_path, [STALE]), "base"]) == 1
        out = capsys.readouterr().out
        assert (
            "design/shop.ds:3  W-REVISION-STALE  REQ-00001-1 was approved and its text changed under the same revision; "
            "write it as REQ-00001-2 and remove REQ-00001-1 in the same commit"
        ) in out
        assert "1 approved artefact(s) changed under their revision" in out

    def test_none_passes_and_says_so(self, repo, tmp_path, capsys):
        assert Job.main([standin(tmp_path, []), "base"]) == 0
        assert (
            "no approved artefact in design/ changed under its revision (base..HEAD)"
            in capsys.readouterr().out
        )

    def test_only_w_revision_stale_is_this_jobs(self, repo, tmp_path, capsys):
        assert Job.main([standin(tmp_path, [OTHER]), "base"]) == 0
        assert "W-SOMETHING-ELSE" not in capsys.readouterr().out

    def test_the_report_holds_the_findings_as_json(self, repo, tmp_path):
        report = tmp_path / "revision-stale.json"
        Job.main([standin(tmp_path, [STALE, OTHER]), "base", "--report", str(report)])
        written = json.loads(report.read_text())
        assert [f["code"] for f in written] == ["W-REVISION-STALE"]
        assert written[0]["location"] == {"file": "design/shop.ds", "line": 3}

    def test_the_committed_design_is_read_not_the_checkout(
        self, repo, tmp_path, capsys
    ):
        """A file the job left in design/ is not part of either version: the stand-in names each file it is given."""
        (repo / "design" / "left-behind.ds").write_text("package x {}\n")
        assert Job.main([standin(tmp_path, "each file seen"), "base"]) == 1
        out = capsys.readouterr().out
        assert "design/shop.ds:1" in out
        assert "left-behind.ds" not in out

    def test_a_ref_git_does_not_know_cannot_be_compared(self, repo, tmp_path, capsys):
        assert Job.main([standin(tmp_path, []), "no-such-ref"]) == 2
        assert (
            "the comparison could not be made: git archive no-such-ref"
            in capsys.readouterr().err
        )

    def test_a_ds_that_fails_cannot_be_compared(self, repo, tmp_path, capsys):
        assert Job.main([standin(tmp_path, [], code=2), "base"]) == 2
        assert "ds delta changes exited 2" in capsys.readouterr().err


@pytest.mark.skipif(not os.environ.get("DS"), reason="DS names no ds to run")
class TestWithTheRealDs:
    def test_an_approved_requirement_reworded_is_stale_and_a_draft_one_is_not(
        self, repo, tmp_path, capsys
    ):
        ds = os.environ["DS"]
        assert Job.main([ds, "base"]) == 1
        out = capsys.readouterr().out
        assert (
            "design/shop.ds:" in out
            and "write it as REQ-00001-2 and remove REQ-00001-1" in out
        )
        (repo / "design" / "shop.ds").write_text(design("in euros", status="draft"))
        git(repo, "commit", "-q", "-am", "draft")
        git(repo, "tag", "-f", "base")
        (repo / "design" / "shop.ds").write_text(design("in cents", status="draft"))
        git(repo, "commit", "-q", "-am", "draft reworded")
        assert Job.main([ds, "base"]) == 0
