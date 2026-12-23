# DriftSpec — a workspace-level specification language and engine. Scaffolded by
# argos init --language cpp; the standard is raised to C++17: the tool is not
# ASIL-bound (argos.toml: NA) and argos-implementation-cpp14 reads C++17 fine
# (hyperstereo precedent).

cmake_minimum_required(VERSION 3.21) # driftcore asks for 3.21 (DS-914)
project(driftspec LANGUAGES C CXX)

option(DS_PYTHON
       "Build driftspec._native, the engine as a Python extension (DS-84)" OFF)
if(DS_PYTHON)
  set(CMAKE_POSITION_INDEPENDENT_CODE ON) # every static library ends up inside
                                          # a shared module
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()
if(MSVC)
  # the sources are UTF-8; the standard library's checked iterators and the
  # usual secure-CRT nagging stay as the platform has them
  add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/W4> /utf-8 /permissive-
                      /Zc:__cplusplus)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX)
else()
  add_compile_options(
    $<$<COMPILE_LANGUAGE:CXX>:-Wall> $<$<COMPILE_LANGUAGE:CXX>:-Wextra>
    $<$<COMPILE_LANGUAGE:CXX>:-Wpedantic>)
endif()
# A product and a sum are rounded one after the other on every processor: GCC
# and Clang fuse them where the processor can (FMA: arm64, and x86-64-v3, the
# default of Ubuntu 26.04's amd64v3 GCC), and a measure of the scene then
# differs in its last digit (DS-1369). MSVC does not fuse unless asked, nor can
# WebAssembly.
if(NOT MSVC AND NOT EMSCRIPTEN)
  add_compile_options(-ffp-contract=off)
endif()
# Built with Emscripten (emcmake), the tree gives the engine for a page in a
# browser and nothing else (REQ-00113-1); the engine throws and catches, and
# WebAssembly exceptions keep that.
if(EMSCRIPTEN)
  add_compile_options(-fwasm-exceptions)
endif()

list(APPEND CMAKE_MODULE_PATH ${CMAKE_SOURCE_DIR}/cmake)
include(argos-coverage OPTIONAL)
include(FetchContent)

# ---- third party: tree-sitter, JSON, GoogleTest, CLI11, miniz ---------------

# Pinned by version and hash (cmake/fleet.cmake, the same file in every C++
# repository of the fleet): from the group's registry in CI (FLEET_REGISTRY),
# from each library's own release archive elsewhere, checked against the same
# hash. The pins are ci-templates' third_party.toml (DS-526, DS-577).
include(fleet)
third_party(
  tree_sitter
  VERSION
  0.25.3
  ARCHIVE
  tree-sitter-0.25.3.tar.gz
  SHA256
  862fac52653bc7bc9d2cd0630483e6bdf3d02bcd23da956ca32663c4798a93e3
  ORIGIN
  https://github.com/tree-sitter/tree-sitter/archive/refs/tags/v0.25.3.tar.gz)
# the release archive: the repository's test data makes a clone 25 MB (DS-182)
third_party(
  nlohmann_json
  VERSION
  3.11.3
  ARCHIVE
  json.tar.xz
  SHA256
  d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
  ORIGIN
  https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz)
third_party(
  googletest
  VERSION
  1.14.0
  ARCHIVE
  googletest-1.14.0.tar.gz
  SHA256
  8ad598c73ad796e0d8280b082cebd82a630d73e73cd3c70057938a6501bba5d7
  ORIGIN
  https://github.com/google/googletest/archive/refs/tags/v1.14.0.tar.gz)
third_party(
  cli11
  VERSION
  2.4.2
  ARCHIVE
  CLI11-2.4.2.tar.gz
  SHA256
  f2d893a65c3b1324c50d4e682c0cdc021dd0477ae2c048544f39eed6654b699a
  ORIGIN
  https://github.com/CLIUtils/CLI11/archive/refs/tags/v2.4.2.tar.gz)
set(JSON_BuildTests
    OFF
    CACHE INTERNAL "")
# miniz: zlib-compatible deflate, to pack the scene inside the viewer page (the
# browser inflates it natively)
third_party(
  miniz
  VERSION
  3.0.2
  ARCHIVE
  miniz-3.0.2.tar.gz
  SHA256
  c4b4c25a4eb81883448ff8924e6dba95c800094a198dc9ce66a292ac2ef8e018
  ORIGIN
  https://github.com/richgel999/miniz/archive/refs/tags/3.0.2.tar.gz)
set(CMAKE_POLICY_VERSION_MINIMUM 3.5) # miniz still declares an old minimum,
                                      # which CMake 4 refuses
set(BUILD_EXAMPLES
    OFF
    CACHE BOOL "" FORCE)
set(BUILD_FUZZERS
    OFF
    CACHE BOOL "" FORCE)
set(BUILD_TESTS
    OFF
    CACHE BOOL "" FORCE)
set(INSTALL_PROJECT
    OFF
    CACHE BOOL "" FORCE)
# cmake --install installs ds alone: no header of googletest (DS-627)
set(INSTALL_GTEST
    OFF
    CACHE BOOL "" FORCE)
if(EMSCRIPTEN)
  FetchContent_MakeAvailable(nlohmann_json miniz)
else()
  FetchContent_MakeAvailable(nlohmann_json googletest cli11 miniz)
endif()

# ---- driftcore: the fleet's language-free core (DS-569) ----------------------

# cmake/fleet.cmake: a local copy when FETCHCONTENT_SOURCE_DIR_DRIFTCORE names
# one; in the fleet's CI (FLEET_GIT), the same change's branch, else main; for
# anyone else, deriva's GitLab at the release pinned below, moved at a driftcore
# release (DS-1018: repositories on GitLab take the fleet from GitLab; CI's
# cpp-pinned builds at this pin). It builds the process's one tree-sitter
# runtime, driftcore::tree_sitter, from the pin declared above, and its own
# build options stay its own. driftspec parses, lays out, draws and writes
# through it. Pinned at v0.2.117: v0.2.115 with DS-1208's facts built once
# (v0.2.116) and values read in place (v0.2.117); driftdomain pins what ds pins
# (DS-1187). Since v0.2.106: the kind table, generic facts and seams; the rule
# validator and evaluator in the core (DS-1201), indexing facts before naming
# entities (DS-1210); the viewer routes (DS-496), the Delta tab's mark (DS-1154)
# and corridor lanes clear of the boxes (DS-1112). v0.2.115 adds only
# RELEASING.md to v0.2.114. v0.2.119 (DS-1162): the viewer's rework, its
# map-played walkthrough steps among it; pinned at the tag's commit. v0.2.120
# (DS-1264): each scene node carries its language, an appended column. v0.2.122
# (DS-952): the scene names the workspaces read together, and the viewer's high
# level by workspace or by source; pinned at the tag's commit. v0.3.0:
# v0.2.122's content under a minor step for the release (DS-1226). v0.3.1
# (DS-1249): the viewer's route() keeps its search in arrays and a heap, the
# same lines; pinned at the tag's commit. v0.3.2 (DS-1273): a rule or table
# whose where binds its ranges is decided from the where's side, not by walking
# their product, the same findings; pinned at the tag's commit. v0.3.3
# (DS-1216): the viewer routes in a Worker when the page can start one, the same
# lines; pinned at the tag's commit. v0.3.4 (DS-1279): a timeline step hands out
# the ladder's pairs it matched, so the Delta tab matches each step once; pinned
# at the tag's commit. v0.3.5 (DS-1280): a line's walk hands the timeline its
# sides, built once per version; pinned at the tag's commit. v0.3.6 (DS-1281): a
# zoom frame finds once what it looked up and cuts a long label by halving, the
# same pixels; pinned at the tag's commit. v0.3.7 (DS-1334): the core places a
# scene that carries a placement profile from its nodes' measures, the boxes
# still optional; ds gives both (DS-1346); pinned at the tag's commit. v0.3.10:
# the scene carries no box, the core places every scene (DS-1348), and a node's
# role, tags and parts (DS-1335); ds gives measures only; pinned at the tag's
# commit. v0.3.11 (DS-1351): the page carries the placer packed; pinned at the
# tag's commit. v0.3.12 (DS-1336): one rule language for the presentation layer,
# read and resolved by the core; pinned at the tag's commit. v0.3.13 (DS-1337):
# the viewer's vocabularies are layers of rules, the core's by role and a tool's
# by kind; pinned at the tag's commit. v0.3.18 (DS-1356): the epic DS-1332
# whole, the one painter (DS-1338), the agent's channel (DS-1339), a colour no
# token of the palette holds a broken rule (DS-1354) and the trace panel drawn
# by its kinds' looks (DS-1355), with the viewer packed when the core compiles
# (DS-1357); pinned at the tag's commit. v0.4.0: v0.3.18's content under a minor
# step for release 3 (DS-1360). v0.4.1 (DS-1369): it builds on GitHub's runners,
# and a drawing's numbers are the same on every processor; pinned at the tag's
# commit. v0.4.3 (DS-1371): two versions pair the same whatever compiler built
# the core, and its texts are UTF-8 under MSVC; pinned at the tag's commit.
# v0.4.9 (DS-1393): the viewer's page is the one ds's scene declares.
fleet_package(
  driftcore PUBLIC https://gitlab.semantiqa.dev/deriva/drift/driftcore.git PIN
  9776c5c882601674405360bcf8a63c74b30ec004)

# ---- the grammar: generated parser.c + the external scanner ------------------
add_library(driftspec_grammar STATIC grammar/src/parser.c grammar/src/scanner.c)
target_include_directories(driftspec_grammar PRIVATE grammar/src)
target_link_libraries(driftspec_grammar PUBLIC driftcore::tree_sitter)

# ---- the engine --------------------------------------------------------------
file(GLOB_RECURSE driftspec_SOURCES CONFIGURE_DEPENDS "src/ds/*.cpp")
# the command line is not the engine: ds_app holds it (DS-311)
list(FILTER driftspec_SOURCES EXCLUDE REGEX "/src/ds/app/")
# A text file embedded in ds as a list of raw string literals of at most about 8
# KB each, cut at a line break (DS-283): MSVC refuses a literal over 16 KB and a
# concatenation over 64 KB, and the viewer page is more. The pieces are joined
# when the program runs. The text must not contain )DSX".
function(ds_embedded_pieces text out)
  set(rest "${text}")
  set(pieces "")
  while(NOT rest STREQUAL "")
    string(LENGTH "${rest}" length)
    if(length LESS_EQUAL 8000)
      set(cut ${length})
    else()
      string(SUBSTRING "${rest}" 0 8000 piece)
      string(FIND "${piece}" "\n" newline REVERSE)
      if(newline LESS 0)
        set(cut 8000)
      else()
        math(EXPR cut "${newline} + 1")
      endif()
    endif()
    string(SUBSTRING "${rest}" 0 ${cut} piece)
    string(SUBSTRING "${rest}" ${cut} -1 rest)
    string(APPEND pieces "R\"DSX(${piece})DSX\",\n")
  endwhile()
  set(${out}
      "${pieces}"
      PARENT_SCOPE)
endfunction()

# the guides of the manual ship inside ds too (DS-272): each
# doc/manual/NN-topic.md becomes a page ds manual <topic> prints and the site
# draws; one source for both. They are the Manual's (DS-342): the file written
# here is the private Manual::buildGuides, which a Manual calls once, when it is
# made
file(GLOB DS_MANUAL_GUIDES CONFIGURE_DEPENDS
     "${CMAKE_SOURCE_DIR}/doc/manual/*.md")
list(SORT DS_MANUAL_GUIDES)
set(DS_MANUAL_PAGES "")
foreach(guide ${DS_MANUAL_GUIDES})
  get_filename_component(topic ${guide} NAME_WE)
  string(REGEX REPLACE "^[0-9]+-" "" topic ${topic})
  file(READ ${guide} text)
  ds_embedded_pieces("${text}" pieces)
  string(APPEND DS_MANUAL_PAGES "    {\"${topic}\", {${pieces}}},\n")
  set_property(
    DIRECTORY
    APPEND
    PROPERTY CMAKE_CONFIGURE_DEPENDS ${guide})
endforeach()
file(
  WRITE ${CMAKE_BINARY_DIR}/generated/ManualGuides.cpp.in
  "#include <string>\n#include <utility>\n#include <vector>\n\n#include \"drift/ds/model/Manual.hpp\"\n\nnamespace drift {\nnamespace ds {\nnamespace model {\nstd::vector<std::pair<std::string, std::string>> Manual::buildGuides() {\n  struct Written {\n    const char* topic;\n    std::vector<const char*> pieces;\n  };\n  const std::vector<Written> written = {\n${DS_MANUAL_PAGES}  };\n  std::vector<std::pair<std::string, std::string>> out;\n  for (const auto& w : written) {\n    std::string text;\n    for (const char* piece : w.pieces) text += piece;\n    out.emplace_back(w.topic, text);\n  }\n  return out;\n}\n}  // namespace model\n}  // namespace ds\n}  // namespace drift\n"
)
configure_file(${CMAKE_BINARY_DIR}/generated/ManualGuides.cpp.in
               ${CMAKE_BINARY_DIR}/generated/ManualGuides.cpp COPYONLY)
# the version of the tool, read from pyproject.toml where it is kept, said by ds
# --version, driftspec.__version__ and the export (DS-278)
file(STRINGS ${CMAKE_SOURCE_DIR}/pyproject.toml DS_VERSION_LINE
     REGEX "^version = \"[^\"]+\"")
string(REGEX REPLACE "^version = \"([^\"]+)\".*" "\\1" DS_VERSION
                     "${DS_VERSION_LINE}")
file(
  WRITE ${CMAKE_BINARY_DIR}/generated/Version.cpp.in
  "#include <string>\n\n#include \"drift/ds/model/Metamodel.hpp\"\n\nnamespace drift {\nnamespace ds {\nnamespace model {\nstd::string Metamodel::version() const { return \"${DS_VERSION}\"; }\n}  // namespace model\n}  // namespace ds\n}  // namespace drift\n"
)
configure_file(${CMAKE_BINARY_DIR}/generated/Version.cpp.in
               ${CMAKE_BINARY_DIR}/generated/Version.cpp COPYONLY)
set_property(
  DIRECTORY
  APPEND
  PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/pyproject.toml)
add_library(
  driftspec STATIC
  ${driftspec_SOURCES} ${CMAKE_BINARY_DIR}/generated/ManualGuides.cpp
  ${CMAKE_BINARY_DIR}/generated/Version.cpp)
target_include_directories(driftspec PUBLIC include)
target_link_libraries(
  driftspec
  PUBLIC driftspec_grammar nlohmann_json::nlohmann_json driftcore::driftcore
  PRIVATE miniz)

# ---- the engine for a page in a browser (REQ-00113-1): ds.js and ds.wasm
# -------
if(EMSCRIPTEN)
  add_executable(ds_wasm app/wasm/main.cpp)
  target_link_libraries(ds_wasm PRIVATE driftspec)
  target_link_options(
    ds_wasm
    PRIVATE
    -fwasm-exceptions
    -sMODULARIZE=1
    -sEXPORT_ES6=1
    -sEXPORT_NAME=createDs
    -sENVIRONMENT=web,worker
    -sALLOW_MEMORY_GROWTH=1
    -sSTACK_SIZE=8MB # the design of driftspec itself recurses deeper than the
                     # default 64 KB (DS-236)
    -sEXPORTED_FUNCTIONS=_ds_playground
    -sEXPORTED_RUNTIME_METHODS=ccall)
  set_target_properties(ds_wasm PROPERTIES OUTPUT_NAME ds)
  # the grammar for the page's editor (DS-269): the parser as a module the
  # tree-sitter runtime of a browser loads, so the editor is coloured by the
  # same grammar and queries as every other editor
  add_custom_command(
    OUTPUT ${CMAKE_BINARY_DIR}/tree-sitter-driftspec.wasm
    COMMAND
      ${CMAKE_C_COMPILER} -o ${CMAKE_BINARY_DIR}/tree-sitter-driftspec.wasm -Os
      -fno-exceptions -fvisibility=hidden -sSIDE_MODULE=2
      -sEXPORTED_FUNCTIONS=_tree_sitter_driftspec
      -I${CMAKE_SOURCE_DIR}/grammar/src ${CMAKE_SOURCE_DIR}/grammar/src/parser.c
      ${CMAKE_SOURCE_DIR}/grammar/src/scanner.c
    DEPENDS ${CMAKE_SOURCE_DIR}/grammar/src/parser.c
            ${CMAKE_SOURCE_DIR}/grammar/src/scanner.c
    VERBATIM)
  add_custom_target(driftspec_grammar_wasm ALL
                    DEPENDS ${CMAKE_BINARY_DIR}/tree-sitter-driftspec.wasm)
  return()
endif()

# prueba's instruction counter (DDEV-1655): the performance budgets count
# executed instructions, not milliseconds. prueba is the fleet's private test
# harness, so an outsider's build has no copy: the tests take its header when
# this build is pointed at one (GitLab CI points it at the pinned prueba wheel,
# .prueba in .gitlab-ci.yml), and the budgets skip naming the reason when it is
# not (tests/support/Budget.hpp).
set(PRUEBA_INCLUDE_DIR
    "$ENV{PRUEBA_INCLUDE_DIR}"
    CACHE
      PATH
      "prueba's C++ include directory (<prueba>/src/prueba/include), for the instruction budgets"
)
if(NOT PRUEBA_INCLUDE_DIR AND FETCHCONTENT_SOURCE_DIR_PRUEBA)
  set(PRUEBA_INCLUDE_DIR "${FETCHCONTENT_SOURCE_DIR_PRUEBA}/src/prueba/include")
endif()
if(PRUEBA_INCLUDE_DIR AND NOT EXISTS
                          "${PRUEBA_INCLUDE_DIR}/prueba/Instructions.hpp")
  message(
    FATAL_ERROR
      "PRUEBA_INCLUDE_DIR=${PRUEBA_INCLUDE_DIR} holds no prueba/Instructions.hpp"
  )
endif()
if(PRUEBA_INCLUDE_DIR)
  message(
    STATUS
      "budgets: instructions counted with ${PRUEBA_INCLUDE_DIR}/prueba/Instructions.hpp"
  )
else()
  message(
    STATUS "budgets: no prueba, the instruction budgets skip naming the reason")
endif()
# ---- the CLI -----------------------------------------------------------------
# ---- the Python face (import driftspec, DS-84, DS-288): the engine as a
# CPython extension, abi3
# ----------
if(DS_PYTHON)
  find_package(Python 3.10 REQUIRED COMPONENTS Interpreter
                                               Development.SABIModule)
  python_add_library(_native MODULE USE_SABI 3.10 WITH_SOABI
                     python/src/native.cpp)
  target_link_libraries(_native PRIVATE driftspec)
  set_target_properties(_native PROPERTIES LIBRARY_OUTPUT_DIRECTORY
                                           ${CMAKE_BINARY_DIR}/python/driftspec)
  if(SKBUILD) # pip install .: the module goes into the package of the wheel
    install(TARGETS _native LIBRARY DESTINATION driftspec COMPONENT python)
    # the live session is driftcore's (DS-1072): the wheel carries drift_core
    # beside driftspec, from the driftcore the build fetched
    install(
      DIRECTORY ${DRIFTCORE_PYTHON_DIR}/drift_core
      DESTINATION .
      COMPONENT python
      PATTERN __pycache__ EXCLUDE)
  endif()
  add_custom_target(
    driftspec_python ALL # the package beside its native module, and driftcore's
                         # live session, importable from the build
    COMMAND
      ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/python/driftspec
      ${CMAKE_BINARY_DIR}/python/driftspec
    COMMAND
      ${CMAKE_COMMAND} -E copy_directory ${DRIFTCORE_PYTHON_DIR}/drift_core
      ${CMAKE_BINARY_DIR}/python/drift_core
    DEPENDS _native)
  # pytest drives the package and its language server from the build
  # (tests/*/python)
  enable_testing()
  add_test(
    NAME python
    COMMAND
      ${Python_EXECUTABLE} -m pytest -q -p no:cacheprovider
      ${CMAKE_SOURCE_DIR}/tests/integration/python
      ${CMAKE_SOURCE_DIR}/tests/system/python)
  set(driftspec_PYTHONPATH ${CMAKE_BINARY_DIR}/python)
  if(PRUEBA_INCLUDE_DIR) # prueba.instructions, for the budget of
                         # test_drawing_cost.py
    get_filename_component(prueba_src "${PRUEBA_INCLUDE_DIR}/../.." ABSOLUTE)
    string(APPEND driftspec_PYTHONPATH ":${prueba_src}")
  endif()
  # DS: the ds binary the system tests run (the manual's and the README's
  # commands, the goldens); without it they skip (DS-349: the manual chapter
  # fell behind the model's relation order and no run noticed)
  set_tests_properties(
    python PROPERTIES ENVIRONMENT
                      "PYTHONPATH=${driftspec_PYTHONPATH};DS=$<TARGET_FILE:ds>")
endif()

# the engine's one call for a page as a shared library, for the playground's
# lesson replay (DS-204): built beside the Python face, whose static libraries
# are position independent
if(DS_PYTHON)
  add_library(ds_browser SHARED app/wasm/main.cpp)
  target_link_libraries(ds_browser PRIVATE driftspec)
endif()

find_package(Threads REQUIRED) # the work runs on a thread with a large stack
                               # (DS-279)
# the command line (ds/app, DS-409): main, CommandLine and one ICommand per verb
# made by CommandFactory, a library of its own beside the engine so that its
# unit tests link it (DS-311)
add_library(
  ds_app STATIC
  src/ds/app/App.cpp
  src/ds/app/CommandFactory.cpp
  src/ds/app/CommandLine.cpp
  src/ds/app/Commands.cpp
  src/ds/app/Disk.cpp
  src/ds/app/GitVersions.cpp
  src/ds/app/Jobs.cpp
  src/ds/app/Output.cpp)
target_link_libraries(
  ds_app
  PUBLIC driftspec CLI11::CLI11 # a verb declares itself on a CLI11 subcommand
  PRIVATE Threads::Threads)
add_executable(ds app/ds/main.cpp)
# what one writer of the theme writes (DS-393): driftcore's writers filled with
# driftspec's palette (DS-647), never shipped; the pages carry it
add_executable(ds_theme app/theme/main.cpp src/ds/theme/DrawingPalette.cpp)
target_include_directories(ds_theme PRIVATE include)
target_link_libraries(ds_theme PRIVATE driftcore::driftcore)
target_link_libraries(ds PRIVATE ds_app)
if(SKBUILD) # pip install driftspec gives the ds command too, beside the package
            # (DS-303)
  install(TARGETS ds RUNTIME DESTINATION ${SKBUILD_SCRIPTS_DIR}
                             COMPONENT python)
else() # cmake --install of a plain build installs the command (DS-627)
  include(GNUInstallDirs)
  install(TARGETS ds RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
if(MSVC)
  target_link_options(ds PRIVATE /STACK:536870912) # the 512 MB the work gets on
                                                   # POSIX (DS-283)
endif()
# Start-up (DS-1233): with libstdc++ shared, the dynamic loader spent 2.19M of a
# 4.20M-instruction start binding its symbols, on every run however small the
# workspace. Linked in, start-up is 2.38M and the loader 0.40M. GCC on Linux
# only: AppleClang and MSVC link their own runtime and take neither flag. Both
# libraries are then in ds, so THIRD_PARTY_NOTICES.md names them.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_link_options(ds PRIVATE -static-libstdc++ -static-libgcc)
endif()

# ---- unit and integration tests: one executable per directory of tests
# (DS-473), test_<level>_<path>, e.g. tests/unit/drift/ds/model ->
# test_unit_drift_ds_model. argos-test-gtest names each test by the file gtest
# says it is written in (DDEV-1563), so the tests' ids are those of one
# executable per file; 245 executables linked the whole engine each, and linking
# them cost more than their tests. ----
enable_testing()
# a build that drops the start-up link options (DS-1233) is caught: ds needs no
# shared libstdc++ or libgcc_s
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_test(
    NAME ds_links_its_cxx_runtime_in
    COMMAND
      sh -c
      "! readelf -d \"$<TARGET_FILE:ds>\" | grep -qE 'libstdc\\+\\+|libgcc_s'")
endif()
# directories whose files keep an executable each: tests/unit/drift/ds/parse,
# where test_parser.cpp and test_queries.cpp each define their own fixture class
# TestParser, which gtest refuses in one executable (DS-473)
set(driftspec_TESTS_ONE_PER_FILE ${CMAKE_SOURCE_DIR}/tests/unit/drift/ds/parse)
function(driftspec_budgets target)
  target_include_directories(${target}
                             PRIVATE ${CMAKE_SOURCE_DIR}/tests/support)
  if(PRUEBA_INCLUDE_DIR)
    target_include_directories(${target} SYSTEM PRIVATE ${PRUEBA_INCLUDE_DIR})
  endif()
  target_compile_definitions(${target}
                             PRIVATE DRIFTSPEC_BUILD_TYPE="${CMAKE_BUILD_TYPE}")
endfunction()
function(driftspec_test target)
  target_link_libraries(${target} PRIVATE driftspec GTest::gtest_main)
  driftspec_budgets(${target})
  target_include_directories(
    ${target} PRIVATE ${CMAKE_SOURCE_DIR}/tests/support) # helpers the tests
                                                         # share (DS-418)
  target_compile_definitions(
    ${target}
    PRIVATE DRIFTSPEC_EXAMPLES_DIR="${CMAKE_SOURCE_DIR}/examples"
            DRIFTSPEC_CORPUS_DIR="${CMAKE_SOURCE_DIR}/tests/corpus"
            DRIFTSPEC_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
            # the design of the driftcore this build fetched, read beside ds's
            # own (DS-975)
            DRIFTCORE_DESIGN_DIR="${driftcore_SOURCE_DIR}/design"
            # driftcore's viewer files, the page ds writes (DS-1072)
            DRIFTCORE_VIEWER_DIR="${DRIFTCORE_VIEWER_DIR}"
            # driftcore's Python, the live session ds runs on (DS-1072)
            DRIFTCORE_PYTHON_DIR="${DRIFTCORE_PYTHON_DIR}")
  # argos-test-gtest's evidence build (-O0, instrumented): a test that times the
  # product skips there, in a unit or integration program too (DS-480, DS-890)
  if(ARGOS_EVIDENCE)
    target_compile_definitions(${target} PRIVATE DS_EVIDENCE_BUILD)
  endif()
  add_test(NAME ${target} COMMAND ${target})
endfunction()
function(driftspec_test_groups level)
  file(GLOB_RECURSE sources CONFIGURE_DEPENDS "tests/${level}/*/test_*.cpp")
  set(dirs)
  foreach(test_src IN LISTS sources)
    get_filename_component(dir ${test_src} DIRECTORY)
    list(APPEND dirs ${dir})
  endforeach()
  list(REMOVE_DUPLICATES dirs)
  foreach(dir IN LISTS dirs)
    file(RELATIVE_PATH path ${CMAKE_SOURCE_DIR}/tests/${level} ${dir})
    string(REPLACE "/" "_" path ${path})
    set(test_name test_${level}_${path})
    file(GLOB group CONFIGURE_DEPENDS "${dir}/test_*.cpp")
    if(dir IN_LIST driftspec_TESTS_ONE_PER_FILE)
      foreach(test_src IN LISTS group)
        get_filename_component(one ${test_src} NAME_WE)
        add_executable(${one} ${test_src})
        driftspec_test(${one})
      endforeach()
      continue()
    endif()
    add_executable(${test_name} ${group})
    if(dir MATCHES "/tests/${level}/drift/ds/app$") # the command line's
                                                    # classes, run
      # in process (DS-311, DS-409)
      target_link_libraries(${test_name} PRIVATE ds_app)
    endif()
    driftspec_test(${test_name})
  endforeach()
endfunction()
driftspec_test_groups(unit)
driftspec_test_groups(integration)

# ---- system qualification: tests/system/**/test_*.cpp drive the ds binary from
# outside ----
file(GLOB_RECURSE driftspec_SYSTEM_TESTS CONFIGURE_DEPENDS
     "tests/system/*/test_*.cpp")
foreach(test_src IN LISTS driftspec_SYSTEM_TESTS)
  get_filename_component(test_name ${test_src} NAME_WE)
  add_executable(${test_name} ${test_src})
  target_link_libraries(${test_name} PRIVATE nlohmann_json::nlohmann_json
                                             GTest::gtest_main)
  target_compile_definitions(
    ${test_name}
    PRIVATE DRIFTSPEC_EXAMPLES_DIR="${CMAKE_SOURCE_DIR}/examples"
            DRIFTSPEC_CORPUS_DIR="${CMAKE_SOURCE_DIR}/tests/corpus"
            DRIFTSPEC_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
            DRIFTCORE_DESIGN_DIR="${driftcore_SOURCE_DIR}/design"
            DRIFTSPEC_DS_BIN="$<TARGET_FILE:ds>")
  driftspec_budgets(${test_name})
  # argos-test-gtest's evidence build (-O0, instrumented): a test that times the
  # product skips there (DS-480)
  if(ARGOS_EVIDENCE)
    target_compile_definitions(${test_name} PRIVATE DS_EVIDENCE_BUILD)
  endif()
  add_dependencies(${test_name} ds)
  if(test_name STREQUAL "test_walkthrough_cli")
    # it reads the page as the engine packs it and says what the door writes
    # (DS-483)
    target_link_libraries(${test_name} PRIVATE driftspec)
  endif()
  add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()

# ---- the viewer's own code, run by node (DS-130): the tours it replays from
# what ds writes ----
find_program(DS_NODE node)
if(DS_NODE)
  # vitest (DS-329) comes from the package.json at the root: npm ci installs it
  add_test(
    NAME viewer_tours
    # --dir, not a filter: a filter also matches driftcore's viewer tests, which
    # a build inside the checkout fetches with its sources (DS-1369)
    COMMAND ${DS_NODE} ${CMAKE_SOURCE_DIR}/node_modules/vitest/vitest.mjs run
            --dir ${CMAKE_SOURCE_DIR}/tests/integration/viewer
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
  set_tests_properties(
    viewer_tours
    PROPERTIES
      ENVIRONMENT
      "DS=$<TARGET_FILE:ds>;VIEWER=${DRIFTCORE_VIEWER_DIR}/scene.html;VIEWER_DIR=${DRIFTCORE_VIEWER_DIR};ROOT=${CMAKE_SOURCE_DIR}"
  )
else()
  # no node: the test fails rather than vanish, so a runner without it is
  # noticed
  add_test(NAME viewer_tours COMMAND ${CMAKE_COMMAND} -E false)
endif()

# ---- the pages' theme regions as the theme writes them (DS-393) ----
find_program(DS_THEME_PYTHON3 python3)
if(DS_THEME_PYTHON3)
  add_test(
    NAME theme_pages
    COMMAND ${DS_THEME_PYTHON3} ${CMAKE_SOURCE_DIR}/tools/theme.py --ds-theme
            $<TARGET_FILE:ds_theme> --check
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
else()
  add_test(NAME theme_pages COMMAND ${CMAKE_COMMAND} -E false)
endif()

# ---- every format of every document, pinned as golden files (DS-395): the ds
# built here against tests/system/python/golden/expected. The comparison runs as
# a plain script (--check), so it needs python3 and nothing installed in it: a
# local failure is a document that differs, never a missing pytest. ----
find_program(DS_PYTHON3 python3)
if(DS_PYTHON3)
  add_test(
    NAME golden
    COMMAND ${DS_PYTHON3} ${CMAKE_SOURCE_DIR}/tests/system/python/test_golden.py
            --check --ds $<TARGET_FILE:ds>
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
else()
  # no python: the test fails rather than vanish, so a runner without it is
  # noticed
  add_test(NAME golden COMMAND ${CMAKE_COMMAND} -E false)
endif()

# ---- every test program skips its speed tests in the evidence build (DS-890):
# the tree configured as cpp-evidence configures it, each test compiled with
# DS_EVIDENCE_BUILD. A plain script, as golden is. ----
if(DS_PYTHON3)
  add_test(
    NAME evidence_flags
    COMMAND
      ${DS_PYTHON3}
      ${CMAKE_SOURCE_DIR}/tests/system/python/test_evidence_build.py --check
      --cmake ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR}
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
else()
  add_test(NAME evidence_flags COMMAND ${CMAKE_COMMAND} -E false)
endif()
