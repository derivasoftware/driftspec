"""The using chapter's commands work as printed (VER-00832-1, DS-818): each runs from a checkout, and where the chapter
shows what a command prints, ds prints exactly that."""

from __future__ import annotations

import pathlib
import re
import shutil
import subprocess

from test_golden import ds_binary

__verifies__ = ("VER-00832-1",)

ROOT = pathlib.Path(__file__).resolve().parents[3]
CHAPTER = (ROOT / "doc/manual/05-using.md").read_text(encoding="utf-8")


def run(command: str, cwd: pathlib.Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [ds_binary(), *command.split()[1:]],
        cwd=cwd,
        capture_output=True,
        text=True,
        check=False,
    )


def checkout(tmp_path: pathlib.Path) -> pathlib.Path:
    """A folder with driftspec's examples, the first design as library/library.ds (DS-898), and the design of the
    coverage section as design/shop.ds; a git work tree holding it all in one commit, so ds history has a version to
    read (DS-1082)."""
    shutil.copytree(ROOT / "examples", tmp_path / "examples")
    first = CHAPTER[CHAPTER.index("## A first design") :]
    (tmp_path / "library").mkdir()
    (tmp_path / "library/library.ds").write_text(
        re.search(r"```ds\n(.*?)```", first, re.S).group(1), encoding="utf-8"
    )
    section = CHAPTER[CHAPTER.index("## What is still open: coverage") :]
    (tmp_path / "design").mkdir()
    (tmp_path / "design/shop.ds").write_text(
        re.search(r"```ds\n(.*?)```", section, re.S).group(1), encoding="utf-8"
    )
    git = [
        "git",
        "-c",
        "user.name=ds",
        "-c",
        "user.email=ds@example.invalid",
        "-c",
        "commit.gpgsign=false",
        "-C",
        str(tmp_path),
    ]
    subprocess.run([*git, "init", "-q"], check=True)
    subprocess.run([*git, "add", "-A"], check=True)
    subprocess.run([*git, "commit", "-q", "-m", "the manual's folder"], check=True)
    return tmp_path


class TestManualCommands:
    def test_every_command_of_the_list_runs(self, tmp_path):
        cwd = checkout(tmp_path)
        listed = re.search(r"## The commands.*?```bash\n(.*?)```", CHAPTER, re.S).group(
            1
        )
        commands = [line.split("#")[0].strip() for line in listed.splitlines()]
        assert (
            len(commands) == 10
        )  # ds skill print, not install: a test writes nothing in the home folder (DS-898)
        for command in commands:
            done = run(command, cwd)
            assert done.returncode == 0, command + "\n" + done.stderr

    def test_what_the_chapter_shows_is_what_ds_prints(self, tmp_path):
        cwd = checkout(tmp_path)
        shown = []
        for block in re.findall(r"^```\n(\$ ds .*?)^```", CHAPTER, re.S | re.M):
            for part in block.split("$ ")[1:]:
                command, _, printed = part.partition("\n")
                done = run(command, cwd)
                assert (
                    done.stdout + done.stderr
                ).splitlines() == printed.splitlines(), command
                shown.append(command.split()[1])
        assert shown == [
            "check",
            "check",
            "query",
            "query",
            "query",
        ]  # the first design checks clean (DS-898)
