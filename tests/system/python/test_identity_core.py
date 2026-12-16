"""Each side of the identity gate is built with the driftcore it ships (DS-1125): main's at its pin, the change's at
its driftcore branch when one has its name, else at its pin, so a pin move shows what it changes. A bare repository
stands in for driftcore."""

import importlib.util
import pathlib
import subprocess
import sys

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[3]
spec = importlib.util.spec_from_file_location(
    "identity_core", ROOT / "tools" / "identity_core.py"
)
identity_core = importlib.util.module_from_spec(spec)
sys.modules["identity_core"] = identity_core
spec.loader.exec_module(identity_core)


@pytest.fixture
def driftcore(tmp_path: pathlib.Path) -> str:
    """A driftcore with main and one change's branch."""
    work, bare = tmp_path / "work", tmp_path / "driftcore.git"
    git = [
        "git",
        "-c",
        "user.name=t",
        "-c",
        "user.email=t@t",
        "-c",
        "init.defaultBranch=main",
    ]
    subprocess.run(git + ["init", "-q", str(work)], check=True)
    subprocess.run(
        git + ["-C", str(work), "commit", "-q", "--allow-empty", "-m", "core"],
        check=True,
    )
    subprocess.run(git + ["-C", str(work), "branch", "dev/ds-1-across"], check=True)
    subprocess.run(git + ["clone", "-q", "--bare", str(work), str(bare)], check=True)
    return str(bare)


class TestIdentityCore:
    def test_mains_side_is_built_at_its_pin_whatever_the_change(self, driftcore):
        assert identity_core.CoreChoice(driftcore, "dev/ds-1-across").arguments(
            "base"
        ) == ["-DFLEET_PINNED=1"]

    def test_a_change_whose_driftcore_branch_has_its_name_is_built_on_that_branch(
        self, driftcore
    ):
        # said empty, so a build directory used again does not keep a pin from before
        assert identity_core.CoreChoice(driftcore, "dev/ds-1-across").arguments(
            "change"
        ) == ["-DFLEET_PINNED="]

    def test_a_change_with_no_driftcore_branch_is_built_at_its_pin(self, driftcore):
        assert identity_core.CoreChoice(driftcore, "dev/ds-2-pin-move").arguments(
            "change"
        ) == ["-DFLEET_PINNED=1"]
        assert identity_core.CoreChoice(driftcore, "").arguments("change") == [
            "-DFLEET_PINNED=1"
        ]

    def test_the_change_and_the_repository_come_from_fleets_environment(
        self, monkeypatch
    ):
        monkeypatch.setenv("FLEET_GIT", "https://example.invalid/drift")
        monkeypatch.delenv("FLEET_CHANGE", raising=False)
        monkeypatch.setenv("CI_MERGE_REQUEST_SOURCE_BRANCH_NAME", "dev/ds-3-mr")
        choice = identity_core.CoreChoice.from_environment()
        assert (choice.repository, choice.change) == (
            "https://example.invalid/drift/driftcore.git",
            "dev/ds-3-mr",
        )
        monkeypatch.setenv("FLEET_CHANGE", "dev/ds-4-local")
        assert identity_core.CoreChoice.from_environment().change == "dev/ds-4-local"
