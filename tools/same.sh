#!/usr/bin/env bash
# Compare what two builds of ds write, byte for byte (doc/design-practices.md: a refactor proves it changed
# nothing): tools/identity.py over every workspace of the repository, its probes and a large generated one, every
# output of each, the manual and the commands' help (DS-577, B6). Given workspaces, it compares those alone.
#
#   tools/same.sh <ds-before> <ds-after> [workspace ...] [--report FILE] [--jobs N]
#
# Exits 0 when nothing differs, 1 with the list of what does. To compare what main and a change ship, as CI's
# identity job does, configure each build with the driftcore it ships (DS-1125):
#   cmake -S <main's tree> -B <before> $(python3 tools/identity_core.py base)
#   cmake -S . -B <after> $(python3 tools/identity_core.py change)
exec python3 "$(dirname "$0")/identity.py" "$@"
