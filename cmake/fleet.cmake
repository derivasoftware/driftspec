# cmake-format: off
# fleet.cmake: how a drift repository takes its C++ dependencies (DDEV-1571, the cpp-packages study).
#
# fleet_package(<name>): a library of the fleet, asked for by name alone and never pinned (flota's rule).
#   1. FETCHCONTENT_SOURCE_DIR_<NAME>, when set, wins: flota provision points it at the copy of the same
#      change on this machine, else at the trunk's checkout. Nothing is fetched.
#   2. Otherwise its repository under FLEET_GIT, on the branch of the same change when the repository has
#      one, else on main. The change is FLEET_CHANGE, or the merge request's source branch in GitLab CI:
#      a change across repositories uses the same branch name in each.
#
# third_party(<name> VERSION <v> ARCHIVE <file> SHA256 <hash> ORIGIN <url>): a library from outside the fleet,
#   pinned by version and hash. With FLEET_REGISTRY set it comes from the group's generic package registry,
#   at <FLEET_REGISTRY>/<name>/<v>/<file>, so CI never reaches the internet; without it, from its ORIGIN,
#   checked against the same hash. FETCHCONTENT_SOURCE_DIR_<NAME> builds it from a checkout, offline.
#   It only declares: the first declaration of a name wins, so a library the fleet's lower layers also pin
#   is taken at this pin, and whoever uses it makes it available.
#
# This file is the same in every repository of the fleet that builds C++.
# cmake-format: on
include_guard(GLOBAL)
include(FetchContent)

set(FLEET_GIT
    "$ENV{FLEET_GIT}"
    CACHE STRING "where the fleet's repositories are cloned from")
if(FLEET_GIT STREQUAL "")
  set(FLEET_GIT
      "https://gitlab.semantiqa.dev/deriva/drift"
      CACHE STRING "" FORCE)
endif()
set(FLEET_REGISTRY
    "$ENV{FLEET_REGISTRY}"
    CACHE STRING "the generic package registry of third-party archives")

function(fleet_package name)
  string(TOUPPER "${name}" up)
  if(FETCHCONTENT_SOURCE_DIR_${up})
    set(origin "local copy ${FETCHCONTENT_SOURCE_DIR_${up}}")
    FetchContent_Declare(${name} SOURCE_DIR "${FETCHCONTENT_SOURCE_DIR_${up}}")
  else()
    set(repo "${FLEET_GIT}/${name}.git")
    set(change "$ENV{FLEET_CHANGE}")
    if(change STREQUAL "")
      set(change "$ENV{CI_MERGE_REQUEST_SOURCE_BRANCH_NAME}")
    endif()
    set(ref main)
    if(NOT change STREQUAL "")
      execute_process(
        COMMAND git ls-remote --heads "${repo}" "${change}"
        OUTPUT_VARIABLE heads
        OUTPUT_STRIP_TRAILING_WHITESPACE
        RESULT_VARIABLE rc)
      if(rc EQUAL 0 AND NOT heads STREQUAL "")
        set(ref "${change}")
      endif()
    endif()
    set(origin "${repo} @ ${ref}")
    FetchContent_Declare(
      ${name}
      GIT_REPOSITORY "${repo}"
      GIT_TAG "${ref}"
      GIT_SHALLOW TRUE)
  endif()
  FetchContent_MakeAvailable(${name})
  message(STATUS "fleet: ${name} from ${origin}")
endfunction()

function(third_party name)
  cmake_parse_arguments(PARSE_ARGV 1 tp "" "VERSION;ARCHIVE;SHA256;ORIGIN" "")
  foreach(key VERSION ARCHIVE SHA256 ORIGIN)
    if(NOT tp_${key})
      message(FATAL_ERROR "third_party(${name}): ${key} is required")
    endif()
  endforeach()
  # the registry is private: in a CI job its download carries the job token, as
  # ci-templates' cpp.yml says
  set(auth "")
  if(FLEET_REGISTRY)
    set(url "${FLEET_REGISTRY}/${name}/${tp_VERSION}/${tp_ARCHIVE}")
    if(DEFINED ENV{CI_JOB_TOKEN})
      set(auth HTTP_HEADER "JOB-TOKEN: $ENV{CI_JOB_TOKEN}")
    endif()
  else()
    set(url "${tp_ORIGIN}")
  endif()
  FetchContent_Declare(
    ${name}
    URL "${url}"
    URL_HASH SHA256=${tp_SHA256}
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE ${auth})
  string(TOUPPER "${name}" up)
  if(FETCHCONTENT_SOURCE_DIR_${up})
    message(
      STATUS
        "third party: ${name} ${tp_VERSION} from local copy ${FETCHCONTENT_SOURCE_DIR_${up}}"
    )
  else()
    message(STATUS "third party: ${name} ${tp_VERSION} from ${url}")
  endif()
endfunction()
