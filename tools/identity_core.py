"""Which driftcore each side of the identity gate is built with (DS-1125, CST-00013-1).

The gate compares what main ships with what the merge request ships. main ships ds built at its own pin of driftcore;
the merge request ships ds at its pin too, unless it is one change across repositories whose driftcore branch has
the same name and is not pinned yet. With FLEET_GIT set (the fleet's CI) cmake/fleet.cmake reads no pin unless
FLEET_PINNED is set, so both sides took driftcore's main and a pin move compared main with main.

    python3 tools/identity_core.py base|change

prints the cmake arguments of that side: -DFLEET_PINNED=1, or -DFLEET_PINNED= (empty) when the change builds its
driftcore branch.
The change is FLEET_CHANGE, else the merge request's source branch (as fleet.cmake reads it); the repository is
FLEET_GIT's driftcore, else the fleet's GitLab. The CI identity job configures each side with it, and so does anyone
building the two ds tools/same.sh compares.
"""

from __future__ import annotations

import os
import subprocess
import sys

FLEET_GIT_DEFAULT = "https://gitlab.semantiqa.dev/deriva/drift"
PINNED = ["-DFLEET_PINNED=1"]
ON_BRANCH = [
    "-DFLEET_PINNED="
]  # said empty, not left out: a build directory used again keeps a 1 in its cache


class CoreChoice:
    """The driftcore one side of the gate is built with, from the change's name and whether driftcore has its branch."""

    def __init__(self, repository: str, change: str) -> None:
        self.repository = repository
        self.change = change

    @classmethod
    def from_environment(cls) -> "CoreChoice":
        git = os.environ.get("FLEET_GIT") or FLEET_GIT_DEFAULT
        change = (
            os.environ.get("FLEET_CHANGE")
            or os.environ.get("CI_MERGE_REQUEST_SOURCE_BRANCH_NAME")
            or ""
        )
        return cls(f"{git}/driftcore.git", change)

    def has_branch(self) -> bool:
        """Whether driftcore has a branch named as the change: the same change across the two repositories."""
        if not self.change:
            return False
        heads = subprocess.run(
            ["git", "ls-remote", "--heads", self.repository, self.change],
            capture_output=True,
            text=True,
            check=True,
        ).stdout
        return bool(heads.strip())

    def arguments(self, side: str) -> list[str]:
        """main's side at its pin; the change's at its driftcore branch when there is one, else at its pin."""
        if side == "base":
            return PINNED
        if side == "change":
            return ON_BRANCH if self.has_branch() else PINNED
        raise ValueError(f"no side {side!r}: base or change")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("usage: tools/identity_core.py base|change")
    choice = CoreChoice.from_environment()
    arguments = choice.arguments(sys.argv[1])
    # said on stderr, so the job's log shows which driftcore each side took: a merged driftcore branch left undeleted
    # is still a branch, and would be built in place of the pin
    where = "its pin" if arguments == PINNED else f"driftcore's branch {choice.change}"
    print(
        f"identity: the {sys.argv[1]} side builds driftcore at {where}", file=sys.stderr
    )
    print(" ".join(arguments))
