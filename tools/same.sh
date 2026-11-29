#!/usr/bin/env bash
# Compare what two builds of ds write, byte for byte (doc/design-practices.md: a refactor proves it changed
# nothing): tools/identity.py over every workspace of the repository, its probes and a large generated one, every
# output of each, the manual and the commands' help (DS-577, B6). Given workspaces, it compares those alone.
#
#   tools/same.sh <ds-before> <ds-after> [workspace ...] [--report FILE] [--jobs N]
#
# Exits 0 when nothing differs, 1 with the list of what does.
exec python3 "$(dirname "$0")/identity.py" "$@"
