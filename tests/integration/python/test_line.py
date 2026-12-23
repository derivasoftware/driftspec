"""The live session's Delta tab from Python (DS-1153, REQ-01610-1): the line ds history writes, read by the hook the
session asks (driftspec.line), and a page that carries the tab."""

import json
import os
import subprocess

import driftspec
import pytest

__verifies__ = ("VER-01611-1",)

SHOP = "package shop {\n  module store {\n    class %s {\n      + total() -> int\n    }\n  }\n}\n"


def git(root, *words):
    subprocess.run(
        [
            "git",
            "-C",
            str(root),
            "-c",
            "user.name=ds",
            "-c",
            "user.email=ds@example.invalid",
            *words,
        ],
        check=True,
        capture_output=True,
    )


@pytest.fixture(autouse=True)
def built_ds(monkeypatch):
    """The ds a build hands over as $DS (CI's build-py/ds), found as the hook finds it: on the PATH."""
    if os.environ.get("DS"):
        monkeypatch.setenv(
            "PATH",
            os.path.dirname(os.path.abspath(os.environ["DS"]))
            + os.pathsep
            + os.environ["PATH"],
        )


@pytest.fixture
def repo(tmp_path):
    """A git repository of two commits of one workspace: Cart, then Cart renamed Basket."""
    design = tmp_path / "design"
    design.mkdir()
    git(tmp_path, "init", "-q")
    for name, subject in (("Cart", "the shop"), ("Basket", "Cart is a basket")):
        (design / "shop.ds").write_text(SHOP % name)
        git(tmp_path, "add", "-A")
        git(tmp_path, "commit", "-q", "-m", subject)
    return design


class TestLine:
    def test_the_hook_reads_the_line_as_ds_history_writes_it(self, repo):
        lines = driftspec.line(repo)
        index = json.loads(lines[0])
        assert [e["title"] for e in index["entries"]] == ["Cart is a basket"]
        assert index["entries"][0]["counts"] == {
            "renamed": 2
        }  # the class and its one member, as ds delta changes counts them
        assert json.loads(lines[1])["title"] == "Cart is a basket"

    def test_a_folder_outside_git_has_no_line(self, tmp_path):
        (tmp_path / "shop.ds").write_text(SHOP % "Cart")
        with pytest.raises(RuntimeError):
            driftspec.line(tmp_path)

    def test_a_page_asked_for_the_line_carries_more_than_one_not_asked(self):
        ws = driftspec.Workspace({"shop.ds": SHOP % "Cart"})
        assert len(ws.page("shop", [], line=True)) > len(ws.page("shop", []))
        assert ws.page("shop", []) == ws.page(
            "shop"
        )  # a page not asked is written as it was
