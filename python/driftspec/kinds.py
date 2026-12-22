"""The kinds of the driftspec domain as Python classes (DS-1366): those of driftspec_kinds, the native module
driftdomain generates from domains/driftspec, and KINDS, each class by its kind's qualified name.

An entity is a reference to what a Store holds: its members read and write the store, its name is its whole identity
(p@m::C::f), a ref gives the entities it names and an inverse those that name it.
"""

from __future__ import annotations

try:
    import driftspec_kinds as _native
    from driftspec_kinds import *  # noqa: F403
except ImportError as missing:  # the extra's wheel, not the package's
    raise ImportError(
        "driftspec.kinds needs the wheel driftspec-kinds, on Linux only for now: pip install 'driftspec[typed]'"
    ) from missing

# a kind's class says its qualified name in its doc
KINDS: dict[str, type[_native.Entity]] = {
    c.__doc__ or "": c
    for c in vars(_native).values()
    if isinstance(c, type) and issubclass(c, _native.Entity) and c is not _native.Entity
}
