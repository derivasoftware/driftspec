"""Every test program skips its speed tests in the evidence build (DS-890). A test that times the product reads
DS_EVIDENCE_BUILD and skips, because the evidence build is instrumented and measures no speed (DS-480). Only the system
tests were given it: a unit or integration test's skip never fired, and ADefinitionIsSolvedFromItsCheapestLiteral failed
cpp-evidence on a merge request that did not touch it.

The tree is configured as cpp-evidence configures it (ARGOS_EVIDENCE=ON), nothing is built, and every test file's compile
command must carry the definition. Each dependency is taken from the build ctest runs in (--build), offline, so a run
downloads nothing: driftcore and the third parties are the ones that build already has. ctest runs it as a plain script
(--check), as golden runs:
  python tests/system/python/test_evidence_build.py --check --build <build dir> [--cmake <cmake>]
"""

from __future__ import annotations

import argparse
import json
import pathlib
import shutil
import subprocess
import sys
import tempfile

__verifies__ = ("SVER-00011-4",)

ROOT = pathlib.Path(__file__).resolve().parents[3]


def local_copies(build: pathlib.Path) -> list[str]:
    """The -D options that take each dependency from the copy a configured build already has, and forbid a download:
    the copies it was given (FETCHCONTENT_SOURCE_DIR_*) and the ones it fetched (_deps/<name>-src)."""
    given = {}
    for line in (build / "CMakeCache.txt").read_text(encoding="utf-8").splitlines():
        key, _, value = line.partition("=")
        name = key.split(":", 1)[0]
        if name.startswith("FETCHCONTENT_SOURCE_DIR_") and value:
            given[name] = value
    deps = build / "_deps"
    for src in sorted(deps.glob("*-src")) if deps.is_dir() else []:
        given.setdefault(
            "FETCHCONTENT_SOURCE_DIR_" + src.name[: -len("-src")].upper(), str(src)
        )
    return (
        generator(build)
        + [f"-D{k}={v}" for k, v in sorted(given.items())]
        + ["-DFETCHCONTENT_FULLY_DISCONNECTED=ON"]
    )


def generator(build: pathlib.Path) -> list[str]:
    """The build's own generator: compile_commands.json is written by Ninja and Makefiles, not by Visual Studio,
    CMake's default on Windows (DS-915)."""
    for line in (build / "CMakeCache.txt").read_text(encoding="utf-8").splitlines():
        if line.startswith("CMAKE_GENERATOR:INTERNAL="):
            return ["-G", line.split("=", 1)[1]]
    return []


def without_the_definition(cmake: str, build: pathlib.Path | None = None) -> list[str]:
    """The test files the evidence build compiles without DS_EVIDENCE_BUILD, by their path under tests/."""
    offline = local_copies(build) if build else []
    with tempfile.TemporaryDirectory() as tree:
        done = subprocess.run(
            [
                cmake,
                "-S",
                str(ROOT),
                "-B",
                tree,
                "-DARGOS_EVIDENCE=ON",
                "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
                *offline,
            ],
            capture_output=True,
            text=True,
        )
        if done.returncode:
            sys.exit(
                f"the evidence tree did not configure:\n{done.stdout[-2000:]}{done.stderr[-2000:]}"
            )
        commands = json.loads(
            (pathlib.Path(tree) / "compile_commands.json").read_text(encoding="utf-8")
        )
    for c in commands:  # Windows names them with '\\' (DS-915)
        c["file"] = c["file"].replace("\\", "/")
    tests = [
        c for c in commands if "/tests/" in c["file"] and "/_deps/" not in c["file"]
    ]
    assert tests, "no test file was configured"
    return sorted(
        c["file"].split("/tests/", 1)[1]
        for c in tests
        if "DS_EVIDENCE_BUILD" not in c.get("command", " ".join(c.get("arguments", [])))
    )


def a_build_here() -> pathlib.Path | None:
    """A build of this tree already configured beside it, whose dependencies are reused: build locally, build-py in
    CI's python job. None when there is none, and then the dependencies are fetched."""
    for cache in sorted(
        ROOT.glob("*/CMakeCache.txt"), key=lambda c: c.parent.name != "build"
    ):
        if f"CMAKE_HOME_DIRECTORY:INTERNAL={ROOT.as_posix()}" in cache.read_text(
            encoding="utf-8"
        ):  # CMake writes it with /
            return cache.parent
    return None


def test_every_test_file_is_compiled_with_ds_evidence_build_in_the_evidence_build():
    if shutil.which("cmake") is None:
        import pytest

        pytest.skip("no cmake here: ctest runs it in cpp-test")
    assert without_the_definition("cmake", a_build_here()) == []


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument(
        "--check", action="store_true", help="run without pytest, as ctest does"
    )
    ap.add_argument("--cmake", default="cmake")
    ap.add_argument(
        "--build",
        type=pathlib.Path,
        help="a configured build whose dependencies are reused, offline",
    )
    args = ap.parse_args(argv)
    missing = without_the_definition(args.cmake, args.build)
    for f in missing:
        print(f"compiled without DS_EVIDENCE_BUILD in the evidence build: tests/{f}")
    print(f"{len(missing)} test files without it")
    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main())
