"""An outsider's smoke test of an installed DriftSpec (RELEASE-0.3.md §4, §5).

Run with the Python of a fresh venv where only the wheel (with [lsp], and [typed] or not) is installed, from any folder:
    python wheel_smoke.py <examples folder> [expected version | --version-of <pyproject.toml>]
The wheels' test-command runs it with --version-of (DS-920): the version expected is the one pyproject.toml names.
Exits 1 on the first step that does not do what an outsider is told it does. Same on Linux, Windows and macOS.
"""

import json
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

EXAMPLES = ["hola", "shop", "lending", "states", "inih", "c-inih"]


def run(*args: str) -> str:
    print("$", " ".join(args), flush=True)
    done = subprocess.run(
        args, capture_output=True, text=True, encoding="utf-8", errors="replace"
    )
    print(
        done.stdout[-400:],
        done.stderr[-400:],
        f"-> rc {done.returncode}",
        sep="\n",
        flush=True,
    )
    if done.returncode != 0:
        sys.exit(f"FAILED: {' '.join(args)}")
    return done.stdout


def main() -> None:
    examples = pathlib.Path(sys.argv[1]).resolve()
    expected = sys.argv[2] if len(sys.argv) > 2 else None
    if (
        expected == "--version-of"
    ):  # [project].version of the pyproject given, read without tomllib (Python 3.10)
        text = pathlib.Path(sys.argv[3]).read_text(encoding="utf-8")
        project = re.search(r"^\[project\]\s*$(.*?)(?=^\[|\Z)", text, re.M | re.S)
        found = (
            re.search(r'^version\s*=\s*"([^"]+)"', project.group(1), re.M)
            if project
            else None
        )
        expected = (
            found.group(1)
            if found
            else sys.exit(f"FAILED: {sys.argv[3]} names no [project] version")
        )
    ds = shutil.which("ds") or sys.exit("FAILED: no ds on PATH")
    version = run(ds, "--version").split()[-1]
    if expected and version != expected:
        sys.exit(f"FAILED: ds says {version}, expected {expected}")
    for name in EXAMPLES:
        if " 0 findings" not in run(ds, "check", str(examples / name)):
            sys.exit(f"FAILED: {name} does not check clean")
    json.loads(run(ds, "check", str(examples / "hola"), "-j", "2", "--json"))
    with tempfile.TemporaryDirectory(
        prefix="ds smoke "
    ) as tmp:  # a space in the path, as on Windows home folders
        out = pathlib.Path(tmp)
        run(ds, "render", str(examples / "hola"), "-o", str(out / "hola.html"))
        run(
            ds,
            "render",
            str(examples / "hola"),
            "SEQ_Greet",
            "-f",
            "svg",
            "-o",
            str(out / "greet.svg"),
        )
        if (
            not (out / "greet.svg")
            .read_text(encoding="utf-8")
            .lstrip()
            .startswith("<svg")
        ):
            sys.exit("FAILED: greet.svg is not an SVG")
    if len(run(ds, "skill", "print").splitlines()) < 50:
        sys.exit("FAILED: ds skill print is nearly empty")
    import driftspec

    if expected and driftspec.__version__ != expected:
        sys.exit(f"FAILED: driftspec.__version__ is {driftspec.__version__}")
    if driftspec.check(str(examples / "hola")).errors:
        sys.exit("FAILED: driftspec.check finds errors in hola")
    typed_smoke(examples)
    for tool in ("driftspec-lsp", "driftspec-live"):
        run(shutil.which(tool) or sys.exit(f"FAILED: no {tool} on PATH"), "--help")
    print("SMOKE OK", version)


def typed_smoke(examples: pathlib.Path) -> None:
    """With [typed], the model as the generated classes; without it, driftspec.typed names the extra to install."""
    import driftspec

    try:
        import driftspec_kinds  # noqa: F401
    except ImportError:
        try:
            import driftspec.typed  # noqa: F401
        except ImportError as missing:
            if "driftspec[typed]" not in str(missing):
                sys.exit(
                    f"FAILED: driftspec.typed without driftspec-kinds says {missing}"
                )
            return
        sys.exit("FAILED: driftspec.typed imported without driftspec-kinds")
    from driftspec import kinds

    typed = driftspec.load(str(examples / "shop")).typed()
    if not typed.entities or not typed.of(kinds.Entity):
        sys.exit("FAILED: driftspec's typed model of shop is empty")


if __name__ == "__main__":
    main()
