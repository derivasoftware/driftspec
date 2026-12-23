"""CST-00010-1 and CST-00011-1 from outside: what DriftSpec ships carries its licence and the notices of the
third-party code in it."""

import pathlib
import re

import pytest
import tomllib

__verifies__ = ("VER-00641-1",)

ROOT = pathlib.Path(__file__).resolve().parents[3]
NOTICES = (ROOT / "THIRD_PARTY_NOTICES.md").read_text()


@pytest.mark.verifies("SVER-00026-5")
class TestRelease:
    def test_every_dependency_the_build_fetches_has_its_notice_with_the_version_pinned(
        self,
    ):
        cmake = (ROOT / "CMakeLists.txt").read_text()
        # each third party is pinned by version, archive and hash through fleet.cmake (DS-577)
        pins = re.findall(r"third_party\(\s*(\w+)\s+VERSION\s+v?(\S+)", cmake)
        assert len(pins) == 5
        names = {
            "tree_sitter": "tree-sitter",
            "nlohmann_json": "JSON for Modern C++",
            "googletest": "GoogleTest",
            "cli11": "CLI11",
            "miniz": "miniz",
        }
        for name, version in pins:
            assert f"## {names[name]}" in NOTICES, name  # its licence text
            assert (
                f"| {version} |" in NOTICES
            ), name  # the version that is built, in the table
        # the compiler's own runtime, which ds links in with GCC on Linux (DS-1233)
        assert "-static-libstdc++ -static-libgcc" in cmake
        assert "## GCC runtime libraries" in NOTICES
        assert "GCC RUNTIME LIBRARY EXCEPTION" in NOTICES

    def test_every_package_the_build_takes_by_name_has_its_notice(self):
        # driftcore and any other package of the fleet, taken by name (cmake/fleet.cmake, DS-577), and by a public pin
        # outside the fleet (DS-914): its row in the table and its licence section, as each pinned third party has
        packages = re.findall(
            r"^fleet_package\(\s*(\w+)", (ROOT / "CMakeLists.txt").read_text(), re.M
        )
        assert packages, "the build takes driftcore by name"
        for name in packages:
            assert f"## {name}" in NOTICES, name
            assert f"| {name}," in NOTICES, name

    def test_every_package_of_the_fleet_is_fetched_from_deriva_s_gitlab_at_a_pin(self):
        # repositories on GitLab take the fleet from GitLab (DS-1018): each fleet_package() names its
        # repository on deriva's GitLab and pins a tag or a whole commit, never a branch; CI's cpp-pinned builds at it
        calls = re.findall(
            r"^fleet_package\(([^)]*)\)", (ROOT / "CMakeLists.txt").read_text(), re.M
        )
        assert calls, "the build takes driftcore"
        for call in calls:
            words = call.split()
            assert "PUBLIC" in words and "PIN" in words, call
            public, pin = (
                words[words.index("PUBLIC") + 1],
                words[words.index("PIN") + 1],
            )
            assert (
                public.startswith("https://gitlab.semantiqa.dev/deriva/")
                and "github" not in public
            ), public
            assert re.fullmatch(r"[0-9a-f]{40}|v?\d+\.\d+\.\d+", pin), pin
        assert "cpp-pinned:" in (ROOT / ".gitlab-ci.yml").read_text()

    def test_the_wheel_and_the_site_ship_the_notices(self):
        wheel = tomllib.loads((ROOT / "pyproject.toml").read_text())["tool"][
            "scikit-build"
        ]["wheel"]
        assert "THIRD_PARTY_NOTICES.md" in wheel["license-files"]
        assert (
            "THIRD_PARTY_NOTICES.md" in (ROOT / "playground" / "build.py").read_text()
        )

    @pytest.mark.verifies("SVER-00027-1")
    def test_the_licence_is_apache_and_the_grammar_mit_with_the_holder_named(self):
        assert (ROOT / "LICENSE").read_text().lstrip().startswith("Apache License")
        assert "Version 2.0, January 2004" in (ROOT / "LICENSE").read_text()
        notice = (ROOT / "NOTICE").read_text()
        assert (
            "Copyright 2026 ARGOSQA SLU (deriva)" in notice
            and "THIRD_PARTY_NOTICES.md" in notice
        )
        grammar = (ROOT / "grammar" / "LICENSE").read_text()
        assert grammar.startswith("MIT License") and "ARGOSQA SLU (deriva)" in grammar
        assert '"license": "MIT"' in (ROOT / "grammar" / "tree-sitter.json").read_text()
        project = tomllib.loads((ROOT / "pyproject.toml").read_text())
        assert project["project"]["license"] == {"text": "Apache-2.0"}
        assert set(project["tool"]["scikit-build"]["wheel"]["license-files"]) >= {
            "LICENSE",
            "NOTICE",
            "grammar/LICENSE",
        }

    @pytest.mark.verifies("SVER-00028-1")
    def test_the_wheel_installs_the_ds_command_beside_the_package(self):
        """pip install driftspec gives ds too (SREQ-00020-1): the build makes it, CMake installs it as a script."""
        build = tomllib.loads((ROOT / "pyproject.toml").read_text())["tool"][
            "scikit-build"
        ]["build"]
        assert "ds" in build["targets"]
        cmake = (ROOT / "CMakeLists.txt").read_text()
        assert re.search(
            r"install\(\s*TARGETS ds\s+RUNTIME DESTINATION \$\{SKBUILD_SCRIPTS_DIR\}",
            cmake,
        )


def _release_versions():
    import importlib.util

    spec = importlib.util.spec_from_file_location(
        "release_versions", ROOT / "tools" / "release_versions.py"
    )
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class TestReleaseVersions:
    """CST-00061-2: release-assets and GitHub's release workflow package a release only when every place names one version (DS-746)."""

    def _release(
        self,
        tmp_path,
        manifest="0.3.0",
        project="0.3.0",
        parser="0.3.0",
        files=(
            "driftspec-0.3.0.tar.gz",
            "driftspec-0.3.0-cp310-abi3-manylinux_2_28_x86_64.whl",
            "driftspec-playground-0.3.0.tar.gz",
        ),
    ):
        (tmp_path / "grammar").mkdir()
        (tmp_path / "grammar/tree-sitter.json").write_text(
            f'{{"metadata": {{"version": "{manifest}"}}}}'
        )
        (tmp_path / "grammar/src").mkdir()
        major, minor, patch = parser.split(".")
        (tmp_path / "grammar/src/parser.c").write_text(
            f"static const TSLanguage language = {{\n  .metadata = {{\n      .major_version = {major},\n      .minor_version = {minor},\n"
            f"      .patch_version = {patch},\n  }},\n}};\n"
        )
        (tmp_path / "pyproject.toml").write_text(
            '[build-system]\nrequires = []\n\n[project]\nname = "driftspec"\n'
            f'version = "{project}"\n\n[tool.x]\nversion = "9.9.9"\n'
        )
        (tmp_path / "release").mkdir()
        for f in files:
            (tmp_path / "release" / f).write_text("")
        rv = _release_versions()
        return rv.disagreements(rv.versions(tmp_path, tmp_path / "release"))

    def test_a_release_whose_places_all_name_one_version_passes(self, tmp_path):
        assert self._release(tmp_path) == []

    def test_a_pyproject_left_behind_the_manifest_is_refused_naming_both(
        self, tmp_path
    ):
        wrong = self._release(
            tmp_path,
            project="0.2.42",
            files=(
                "driftspec-0.2.42.tar.gz",
                "driftspec-0.3.0-cp310-abi3-manylinux_2_28_x86_64.whl",
            ),
        )
        assert len(wrong) == 1
        assert (
            "grammar/tree-sitter.json 0.3.0" in wrong[0]
            and "pyproject.toml 0.2.42" in wrong[0]
        )
        assert "sdist 0.2.42" in wrong[0]

    def test_a_missing_sdist_or_wheel_is_refused(self, tmp_path):
        assert self._release(tmp_path, files=("driftspec-0.3.0.tar.gz",)) == [
            "wheel names no version"
        ]

    def test_wheels_of_two_versions_are_refused(self, tmp_path):
        wrong = self._release(
            tmp_path,
            files=(
                "driftspec-0.3.0.tar.gz",
                "driftspec-0.3.0-cp310-abi3-manylinux_2_28_x86_64.whl",
                "driftspec-0.2.99-cp310-abi3-manylinux_2_28_x86_64.whl",
            ),
        )
        assert wrong == ["wheel names several: 0.2.99, 0.3.0"]

    def test_a_tag_that_disagrees_with_the_version_is_refused_naming_it(self, tmp_path):
        self._release(tmp_path)  # writes the manifest and the pyproject, 0.3.0
        rv = _release_versions()
        wrong = rv.disagreements(rv.versions(tmp_path, None, "v0.3.1"))
        assert wrong == [
            "the places disagree: grammar/tree-sitter.json 0.3.0; pyproject.toml 0.3.0; "
            "grammar/src/parser.c 0.3.0; tag 0.3.1"
        ]

    def test_a_tag_that_names_the_version_passes_before_and_after_the_build(
        self, tmp_path
    ):
        self._release(tmp_path)
        rv = _release_versions()
        assert rv.disagreements(rv.versions(tmp_path, None, "v0.3.0")) == []
        assert (
            rv.disagreements(rv.versions(tmp_path, tmp_path / "release", "v0.3.0"))
            == []
        )
        assert rv.versions(tmp_path, None, "v0.3.0").keys() == {
            "grammar/tree-sitter.json",
            "pyproject.toml",
            "grammar/src/parser.c",
            "tag",
        }

    @pytest.mark.verifies("VER-00972-1")
    def test_a_parser_left_behind_the_manifest_is_refused_naming_it(self, tmp_path):
        wrong = self._release(
            tmp_path, parser="0.2.99"
        )  # DS-1025: a bump that forgot grammar/src/parser.c
        assert len(wrong) == 1
        assert (
            "grammar/src/parser.c 0.2.99" in wrong[0]
            and "grammar/tree-sitter.json 0.3.0" in wrong[0]
        )

    @pytest.mark.verifies("VER-00972-1")
    def test_the_repository_names_one_version_in_its_manifest_pyproject_and_parser(
        self,
    ):
        rv = _release_versions()  # every merge request's checkout, so a bump that leaves one place behind fails (DS-1025)
        said = rv.versions(ROOT, None)
        assert said["grammar/src/parser.c"], "grammar/src/parser.c names no version"
        assert rv.disagreements(said) == []

    def test_the_repository_names_one_version_in_its_manifest_and_pyproject(self):
        rv = _release_versions()
        said = rv.versions(ROOT, ROOT / "no-release-here")
        assert said["grammar/tree-sitter.json"] == said["pyproject.toml"]
