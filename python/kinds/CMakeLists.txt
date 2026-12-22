# The wheel driftspec-kinds (DS-1366, REQ-01769-1): the driftspec domain as the
# native module driftspec_kinds, which driftspec.typed is written over. A
# project of its own, so building ds needs no driftdomain: only this needs it,
# installed at the revision the generated files name (the kinds-wheel job).
#
# cmake -S python/kinds -B build-kinds -DCMAKE_BUILD_TYPE=Release
# -Ddriftdomain_DIR=$(python -c "from driftdomain.installed import Installed;
# print(Installed().cmake())")
#
# cmake --build build-kinds --target driftspec_kinds_wheel
cmake_minimum_required(VERSION 3.24)
project(driftspec_kinds LANGUAGES CXX)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
get_filename_component(DRIFTSPEC_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.."
                       ABSOLUTE)
# the version is driftspec's: one bump moves both
file(
  STRINGS "${DRIFTSPEC_ROOT}/pyproject.toml" version
  REGEX "^version = \"[^\"]+\"$"
  LIMIT_COUNT 1)
string(REGEX REPLACE "^version = \"([^\"]+)\"$" "\\1" version "${version}")
set_property(
  DIRECTORY
  APPEND
  PROPERTY CMAKE_CONFIGURE_DEPENDS "${DRIFTSPEC_ROOT}/pyproject.toml")

find_package(driftdomain REQUIRED)
driftdomain_generate(driftspec_kinds DD "${DRIFTSPEC_ROOT}/domains/driftspec"
                     PYTHON driftspec_kinds)
driftdomain_wheel(
  driftspec_kinds
  VERSION
  "${version}"
  NAME
  driftspec-kinds
  SUMMARY
  "DriftSpec's domain as Python classes over its C++ store, for driftspec.typed"
  NOTICES
  "${DRIFTSPEC_ROOT}/LICENSE"
  "${DRIFTSPEC_ROOT}/NOTICE")
