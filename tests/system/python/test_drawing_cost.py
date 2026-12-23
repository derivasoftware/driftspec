"""CST-00001-4 from outside: a hundred classes load and draw within a budget of instructions, and one class diagram
drawn costs what it shows, not what the design holds (DS-931).

Counted, not timed (DDEV-1655): the instructions executed for the same work are the same on an idle machine and a
loaded one. The counter is prueba's, the fleet's test harness; a run without it, or on a machine that cannot count,
skips the budgets saying why. The clock only guards against a hang (HANG_SECONDS), checked first on every machine, so
CI still catches a runaway.
"""

import time

import driftspec
import pytest

HANG_SECONDS = 10
"""The hang guard, not a budget: thirty times the slowest load and drawing here (about a third of a second), so it fails
on a runaway only."""

HUNDRED_CLASSES_BUDGET = 55_000_000
"""Instructions to load a hundred classes and draw one diagram: half again the 34.5 to 35.0 million counted on a
development machine (DDEV-1655, i5-10600K), a margin for another processor's library routines."""


def classes(folder, modules):
    """`modules` modules of four related classes, each drawn by a diagram of its own, as gen_features.py classes writes them."""
    app = ["package app {"]
    diagrams = []
    for m in range(modules):
        app += [
            f"  module m{m} {{",
            "    class Item {\n      + id: int\n      + size() -> int\n    }",
            "    class Store {\n      - owns many items: std::vector<Item>\n      - refs keeper: Keeper\n      + add(item: Item) -> void\n    }",
            "    class Keeper {\n      - refs store: Store\n      + keep() -> void\n    }",
            "    enum Kind { Small, Large }",
            "  }",
        ]
        diagrams.append(
            f"diagram CL_M{m} {{\n  kind: class\n  include: app@m{m}::*\n}}\n"
        )
    folder.mkdir()
    (folder / "app.ds").write_text("\n".join(app) + "\n}\n")
    (folder / "diagrams.ds").write_text("\n".join(diagrams))
    return str(folder)


@pytest.mark.verifies("SVER-00038-2")
def test_one_class_diagram_is_drawn_at_the_same_cost_whatever_the_size_of_the_design(
    tmp_path,
):
    folder = classes(tmp_path / "hundred", 34)
    small = driftspec.Workspace(classes(tmp_path / "small", 100))
    large = driftspec.Workspace(classes(tmp_path / "large", 1600))
    # the hang guard first, on every machine: the hundred classes loaded and drawn, and the two drawings compared
    start = time.perf_counter()
    assert "<svg" in driftspec.Workspace(folder).render("CL_M0", "svg")
    assert small.render("CL_M0", "svg") == large.render(
        "CL_M0", "svg"
    )  # the same drawing in both
    took = time.perf_counter() - start
    assert took < HANG_SECONDS, f"hung: {took:.1f} s"

    try:
        from prueba import instructions
    except ImportError:
        pytest.skip(
            "no instruction counter: prueba is not importable here (put <prueba>/src on PYTHONPATH)"
        )
    instructions.skip_unless_counting()
    # CST-00001-4's own promise: a workspace of a hundred classes (34 modules of three) loaded and one of its diagrams
    # drawn within its budget
    loaded_and_drawn = instructions.count(
        lambda: driftspec.Workspace(folder).render("CL_M0", "svg")
    ).instructions
    assert (
        loaded_and_drawn < HUNDRED_CLASSES_BUDGET
    ), f"a hundred classes loaded and one diagram drawn in {loaded_and_drawn:,} instructions"

    # Before DS-931 each drawing asked every entity of the model, through its patterns and again to learn whether it was
    # a walkthrough: 0.4 ms at 200 modules, 6.1 ms at 1,600; now 0.3 ms at both. Counted, both drawings execute 1.10
    # million instructions (the first drawing of each, in the comparison above, builds what the next ones reuse), so
    # sixteen times the design is held to under half again the drawing, far below the scan's fifteen times.
    few = instructions.count(lambda: small.render("CL_M0", "svg")).instructions
    many = instructions.count(lambda: large.render("CL_M0", "svg")).instructions
    assert (
        many < 1.5 * few
    ), f"one diagram: {few:,} instructions among 100 modules, {many:,} among 1,600"
