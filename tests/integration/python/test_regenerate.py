"""The files generated from the driftspec domain are what the installed driftdomain generates, byte for byte
(CST-00943-1, DS-970): tools/regenerate.py checks the installed driftdomain is the version and the revision they name,
makes them again and compares. CI's regenerate job installs driftdomain at that revision and runs this; anywhere
without driftdomain installed it skips saying why (the script's exit 77)."""

import os
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[3]


class TestRegenerate:
    @pytest.mark.verifies("VER-00943-1")
    def test_each_generated_file_is_what_the_installed_driftdomain_generates_byte_for_byte(
        self,
    ):
        run = subprocess.run(
            [sys.executable, str(ROOT / "tools" / "regenerate.py")],
            capture_output=True,
            text=True,
            env=dict(os.environ),
        )
        if run.returncode == 77:
            pytest.skip(run.stdout.strip())
        assert run.returncode == 0, run.stdout + run.stderr
