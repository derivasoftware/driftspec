"""The README shows what ds prints (VER-00354-1, DS-621): its example, checked by the ds under test, writes exactly the
console block that follows it, so the first text a newcomer reads cannot drift from the tool."""

from __future__ import annotations

import pathlib
import re
import subprocess

from test_golden import ds_binary

ROOT = pathlib.Path(__file__).resolve().parents[3]


def example_and_console() -> tuple[str, str, list[str]]:
    """The README's first .ds example, the command its console block runs, and the lines it shows."""
    readme = (ROOT / "README.md").read_text(encoding="utf-8")
    example = re.search(r"^```\n(package .*?)^```", readme, re.S | re.M).group(1)
    console = re.search(r"^```console\n\$ (ds check \S+)\n(.*?)^```", readme, re.S | re.M)
    return example, console.group(1), console.group(2).splitlines()


class TestReadme:
    def test_the_example_prints_what_the_readme_shows(self, tmp_path):
        example, command, shown = example_and_console()
        workspace = command.split()[-1]
        (tmp_path / workspace).mkdir()
        (tmp_path / workspace / f"{workspace}.ds").write_text(example, encoding="utf-8")
        done = subprocess.run([ds_binary(), *command.split()[1:]], cwd=tmp_path, capture_output=True, text=True, check=False)
        assert (done.stdout + done.stderr).splitlines() == shown
