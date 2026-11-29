"""CST-00010-1 and CST-00011-1 from outside: what DriftSpec ships carries its licence and the notices of the
third-party code in it."""

import pathlib
import re
import tomllib

ROOT = pathlib.Path(__file__).resolve().parents[3]
NOTICES = (ROOT / "THIRD_PARTY_NOTICES.md").read_text()


class TestRelease:
    def test_every_dependency_the_build_fetches_has_its_notice_with_the_version_pinned(self):
        cmake = (ROOT / "CMakeLists.txt").read_text()
        # each third party is pinned by version, archive and hash through fleet.cmake (DS-577)
        pins = re.findall(r"third_party\(\s*(\w+)\s+VERSION\s+v?(\S+)", cmake)
        assert len(pins) == 5
        names = {"tree_sitter": "tree-sitter", "nlohmann_json": "JSON for Modern C++", "googletest": "GoogleTest", "cli11": "CLI11", "miniz": "miniz"}
        for name, version in pins:
            assert f"## {names[name]}" in NOTICES, name  # its licence text
            assert f"| {version} |" in NOTICES, name  # the version that is built, in the table

    def test_every_package_the_build_takes_by_name_has_its_notice(self):
        # driftcore and any other package of the fleet, taken by name and never pinned (cmake/fleet.cmake, DS-577):
        # its row in the table and its licence section, as each pinned third party has
        packages = re.findall(r"^fleet_package\((\w+)\)", (ROOT / "CMakeLists.txt").read_text(), re.M)
        assert packages, "the build takes driftcore by name"
        for name in packages:
            assert f"## {name}" in NOTICES, name
            assert f"| {name}," in NOTICES, name

    def test_the_wheel_and_the_site_ship_the_notices(self):
        wheel = tomllib.loads((ROOT / "pyproject.toml").read_text())["tool"]["scikit-build"]["wheel"]
        assert "THIRD_PARTY_NOTICES.md" in wheel["license-files"]
        assert "THIRD_PARTY_NOTICES.md" in (ROOT / "playground" / "build.py").read_text()

    def test_the_licence_is_apache_and_the_grammar_mit_with_the_holder_named(self):
        assert (ROOT / "LICENSE").read_text().lstrip().startswith("Apache License")
        assert "Version 2.0, January 2004" in (ROOT / "LICENSE").read_text()
        notice = (ROOT / "NOTICE").read_text()
        assert "Copyright 2026 ARGOSQA SLU (deriva)" in notice and "THIRD_PARTY_NOTICES.md" in notice
        grammar = (ROOT / "grammar" / "LICENSE").read_text()
        assert grammar.startswith("MIT License") and "ARGOSQA SLU (deriva)" in grammar
        assert '"license": "MIT"' in (ROOT / "grammar" / "tree-sitter.json").read_text()
        project = tomllib.loads((ROOT / "pyproject.toml").read_text())
        assert project["project"]["license"] == {"text": "Apache-2.0"}
        assert set(project["tool"]["scikit-build"]["wheel"]["license-files"]) >= {"LICENSE", "NOTICE", "grammar/LICENSE"}

    def test_the_wheel_installs_the_ds_command_beside_the_package(self):
        """pip install driftspec gives ds too (SREQ-00020-1): the build makes it, CMake installs it as a script."""
        build = tomllib.loads((ROOT / "pyproject.toml").read_text())["tool"]["scikit-build"]["build"]
        assert "ds" in build["targets"]
        cmake = (ROOT / "CMakeLists.txt").read_text()
        assert re.search(r"install\(\s*TARGETS ds\s+RUNTIME DESTINATION \$\{SKBUILD_SCRIPTS_DIR\}", cmake)
