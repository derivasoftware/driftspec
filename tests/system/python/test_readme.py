"""The README shows what ds prints (VER-00354-1, DS-621): its example, checked by the ds under test, writes exactly the
console block that follows it, so the first text a newcomer reads cannot drift from the tool."""

from __future__ import annotations

import pathlib
import re
import subprocess

import pytest
from test_golden import ds_binary

ROOT = pathlib.Path(__file__).resolve().parents[3]


def example_and_consoles() -> tuple[str, list[tuple[str, list[str]]]]:
    """The README's first .ds example, and each ds command shown after it, up to the first heading, with its lines."""
    readme = (ROOT / "README.md").read_text(encoding="utf-8")
    found = re.search(r"^```\n(package .*?)^```(.*?)^## ", readme, re.S | re.M)
    consoles = re.findall(
        r"^```console\n\$ (ds .+?)\n(.*?)^```", found.group(2), re.S | re.M
    )
    return found.group(1), [
        (command, shown.splitlines()) for command, shown in consoles
    ]


class TestReadme:
    @pytest.mark.verifies("VER-00354-1")
    def test_the_example_prints_what_the_readme_shows(self, tmp_path):
        example, consoles = example_and_consoles()
        assert [command.split()[1] for command, _ in consoles] == [
            "check",
            "render",
        ]  # the example is drawn too (DS-797)
        for command, shown in consoles:
            workspace = command.split()[2]
            (tmp_path / workspace).mkdir(exist_ok=True)
            (tmp_path / workspace / f"{workspace}.ds").write_text(
                example, encoding="utf-8"
            )
            done = subprocess.run(
                [ds_binary(), *command.split()[1:]],
                cwd=tmp_path,
                capture_output=True,
                text=True,
                check=False,
            )
            assert (done.stdout + done.stderr).splitlines() == shown, command

    @pytest.mark.verifies("VER-00834-1")
    def test_the_build_instructions_install_what_the_viewer_tests_use(self):
        for name in (
            "README.md",
            "CONTRIBUTING.md",
        ):  # without npm ci, ctest's viewer_tours fails on a clean checkout (DS-824)
            blocks = re.findall(
                r"^```bash\n(.*?)^```",
                (ROOT / name).read_text(encoding="utf-8"),
                re.S | re.M,
            )
            (build,) = (b for b in blocks if "ctest --test-dir build" in b)
            assert "npm ci" in build and build.index("npm ci") < build.index(
                "ctest"
            ), name
