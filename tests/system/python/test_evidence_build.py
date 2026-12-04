"""Every test program skips its speed tests in the evidence build (DS-890). A test that times the product reads
DS_EVIDENCE_BUILD and skips, because the evidence build is instrumented and measures no speed (DS-480). Only the system
tests were given it: a unit or integration test's skip never fired, and ADefinitionIsSolvedFromItsCheapestLiteral failed
cpp-evidence on a merge request that did not touch it.

The tree is configured as cpp-evidence configures it (ARGOS_EVIDENCE=ON), nothing is built, and every test file's compile
command must carry the definition. ctest runs it as a plain script (--check), as golden runs:
  python tests/system/python/test_evidence_build.py --check [--cmake <cmake>]
"""

from __future__ import annotations

import argparse
import json
import pathlib
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[3]


def without_the_definition(cmake: str) -> list[str]:
    """The test files the evidence build compiles without DS_EVIDENCE_BUILD, by their path under tests/."""
    with tempfile.TemporaryDirectory() as build:
        subprocess.run([cmake, "-S", str(ROOT), "-B", build, "-DARGOS_EVIDENCE=ON", "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON"],
                       check=True, capture_output=True)
        commands = json.loads((pathlib.Path(build) / "compile_commands.json").read_text())
    tests = [c for c in commands if "/tests/" in c["file"] and "/_deps/" not in c["file"]]
    assert tests, "no test file was configured"
    return sorted(c["file"].split("/tests/", 1)[1] for c in tests
                  if "DS_EVIDENCE_BUILD" not in c.get("command", " ".join(c.get("arguments", []))))


def test_every_test_file_is_compiled_with_ds_evidence_build_in_the_evidence_build():
    if shutil.which("cmake") is None:
        import pytest

        pytest.skip("no cmake here: ctest runs it in cpp-test")
    assert without_the_definition("cmake") == []


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--check", action="store_true", help="run without pytest, as ctest does")
    ap.add_argument("--cmake", default="cmake")
    args = ap.parse_args(argv)
    missing = without_the_definition(args.cmake)
    for f in missing:
        print(f"compiled without DS_EVIDENCE_BUILD in the evidence build: tests/{f}")
    print(f"{len(missing)} test files without it")
    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main())
