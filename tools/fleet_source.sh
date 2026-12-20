#!/usr/bin/env bash
# fleet_source.sh <name> <dest>: a fleet library's source as fleet_package(<name>) takes it (cmake/fleet.cmake), for a
# job that reads it without building (DS-975: argos-diagnose reads driftcore's design beside driftspec's).
#   1. FETCHCONTENT_SOURCE_DIR_<NAME>, when set, is linked at <dest>: the local copy the build uses.
#   2. Otherwise $FLEET_GIT/<name>.git on the branch of the same change (FLEET_CHANGE, or the merge request's source
#      branch) when the repository has it, else at the PIN its fleet_package() declares in CMakeLists.txt (DS-1352),
#      else main. FLEET_PINNED takes the pin and FLEET_TRUNK main, as in fleet.cmake. The token in FLEET_GIT is
#      never printed.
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
if [ -n "${FLEET_PINNED:-}" ] && [ -n "${FLEET_TRUNK:-}" ]; then
  echo "fleet: FLEET_PINNED and FLEET_TRUNK exclude each other" >&2; exit 2
fi
# the pin fleet_package(<name> ... PIN <ref>) declares, read from CMakeLists.txt beside this script
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
pin=$(tr '\n' ' ' < "$root/CMakeLists.txt" | grep -oE "fleet_package\(\s*$name\s[^)]*\)" |
  grep -oE 'PIN\s+[^[:space:])]+' | awk '{print $2}' | head -1 || true)
ref=main how=""
if [ -n "${FLEET_TRUNK:-}" ]; then
  how=" (trunk)"
elif [ -z "${FLEET_PINNED:-}" ] && [ -n "$change" ] && [ -n "$(masked ls-remote --heads "$repo" "$change")" ]; then
  ref=$change how=" (the change's branch)"
elif [ -n "$pin" ]; then
  ref=$pin how=" (pinned)"
fi
if [ "$how" = " (pinned)" ]; then
  # a commit is fetched by itself, as a tag is: a shallow clone reaches a branch or a tag only
  git init -q "$dest"
  git -C "$dest" remote add origin "$repo"
  masked -C "$dest" fetch -q --depth 1 origin "$ref"
  git -C "$dest" -c advice.detachedHead=false checkout -q FETCH_HEAD
else
  masked clone -q --depth 1 --branch "$ref" "$repo" "$dest"
fi
echo "fleet: $name from ${repo##*@} @ $ref$how"
