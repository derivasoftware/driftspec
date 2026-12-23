"""The wheel driftspec-kinds as pip installed it (DS-1366): python/kinds builds it, driftspec[typed] asks for it. Skips
where the module is not installed from its wheel."""

import importlib.metadata
import re
from pathlib import Path

import pytest

__verifies__ = ("VER-01769-1",)

ROOT = Path(__file__).resolve().parents[3]
PYPROJECT = (ROOT / "pyproject.toml").read_text(encoding="utf-8")


@pytest.fixture(scope="module")
def wheel():
    try:
        return importlib.metadata.distribution("driftspec-kinds")
    except importlib.metadata.PackageNotFoundError:
        pytest.skip("the wheel driftspec-kinds is not installed")


class TestKindsWheel:
    def test_the_wheel_has_driftspecs_version_and_carries_its_module_and_types(
        self, wheel
    ):
        assert f'\nversion = "{wheel.version}"\n' in PYPROJECT
        files = {str(f) for f in wheel.files}
        assert {
            "driftspec_kinds/__init__.abi3.so",
            "driftspec_kinds/__init__.pyi",
            "driftspec_kinds/py.typed",
        } <= files
        assert any(f.endswith("licenses/LICENSE") for f in files)

    def test_every_kind_of_the_domain_has_its_class(self, wheel):
        from driftspec import kinds

        declared = set()
        for path in (ROOT / "domains" / "driftspec").rglob("*.dd"):
            text = re.sub(r"//.*", "", path.read_text(encoding="utf-8"))
            declared |= set(
                re.findall(r"^\s*(?:abstract )?entity ([\w.-]+)", text, re.M)
            )
        assert declared == {q.rsplit(".", 1)[-1] for q in kinds.KINDS}

    def test_the_extra_asks_for_it_on_linux_alone_and_driftspecs_build_never_names_driftdomain(
        self,
    ):
        assert "typed = [\"driftspec-kinds; sys_platform == 'linux'\"]" in PYPROJECT
        assert "driftdomain" not in PYPROJECT.split("[tool.ruff]")[0]
        build = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
        assert "find_package(driftdomain" not in build and "python/kinds" not in build
