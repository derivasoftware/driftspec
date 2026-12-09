#!/usr/bin/env bash
# fleet_source.sh <name> <dest>: a fleet library's source as fleet_package(<name>) takes it (cmake/fleet.cmake), for a
# job that reads it without building (DS-975: argos-diagnose reads driftcore's design beside driftspec's).
#   1. FETCHCONTENT_SOURCE_DIR_<NAME>, when set, is linked at <dest>: the local copy the build uses.
#   2. Otherwise $FLEET_GIT/<name>.git on the branch of the same change (FLEET_CHANGE, or the merge request's source
#      branch) when the repository has it, else main; never pinned, as in CI. The token in FLEET_GIT is never printed.
set -euo pipefail
name=${1:?usage: fleet_source.sh <name> <dest>}
dest=${2:?usage: fleet_source.sh <name> <dest>}
up=$(printf '%s' "$name" | tr '[:lower:]' '[:upper:]')
local_copy=$(printenv "FETCHCONTENT_SOURCE_DIR_$up" || true)
# a shell runner keeps <dest> from the last job: what is there goes, so the source is never stale (w2:p23)
case "$dest" in "" | "/" | "." | "..") echo "fleet: refusing to clear '$dest'" >&2; exit 2 ;; esac
rm -rf -- "$dest"
if [ -n "$local_copy" ]; then
  ln -sfn "$local_copy" "$dest"
  echo "fleet: $name from local copy $local_copy"
  exit 0
fi
# git's errors name the repository's URL, credentials and all: masked before they reach the job's log (w2:p23)
masked() { git "$@" 2> >(sed -E 's#(://)[^/@[:space:]]+@#\1***@#g' >&2); }
repo="${FLEET_GIT:-https://gitlab.semantiqa.dev/deriva/drift}/$name.git"
change="${FLEET_CHANGE:-${CI_MERGE_REQUEST_SOURCE_BRANCH_NAME:-}}"
ref=main
if [ -n "$change" ] && [ -n "$(masked ls-remote --heads "$repo" "$change")" ]; then ref=$change; fi
masked clone -q --depth 1 --branch "$ref" "$repo" "$dest"
echo "fleet: $name from ${repo##*@} @ $ref"
