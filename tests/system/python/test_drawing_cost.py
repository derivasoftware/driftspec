"""CST-00001-2 from outside: a hundred classes load and draw in under a hundred milliseconds, and one class diagram
drawn costs what it shows, not what the design holds (DS-931)."""

import time

import driftspec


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
        diagrams.append(f"diagram CL_M{m} {{\n  kind: class\n  include: app@m{m}::*\n}}\n")
    folder.mkdir()
    (folder / "app.ds").write_text("\n".join(app) + "\n}\n")
    (folder / "diagrams.ds").write_text("\n".join(diagrams))
    return str(folder)


def fastest_drawing(workspace, times=30):
    """The least time the first module's diagram took to draw, of `times` drawings: what the machine let it take."""
    best = None
    for _ in range(times):
        start = time.perf_counter()
        svg = workspace.render("CL_M0", "svg")
        took = time.perf_counter() - start
        assert "<svg" in svg
        best = took if best is None else min(best, took)
    return best


def test_one_class_diagram_is_drawn_in_the_same_time_whatever_the_size_of_the_design(tmp_path):
    # CST-00001-2's own promise first: a workspace of a hundred classes (34 modules of three) loaded and one of its
    # diagrams drawn in under a hundred milliseconds, the fastest of three so a busy machine does not decide it
    folder = classes(tmp_path / "hundred", 34)
    took = None
    for _ in range(3):
        start = time.perf_counter()
        assert "<svg" in driftspec.Workspace(folder).render("CL_M0", "svg")
        took = min(took or 1e9, time.perf_counter() - start)
    assert took < 0.1, f"a hundred classes loaded and one diagram drawn in {took * 1000:.0f} ms, the fastest of three"

    # Before DS-931 each drawing asked every entity of the model, through its patterns and again to learn whether it was
    # a walkthrough: 0.4 ms at 200 modules, 6.1 ms at 1,600; now 0.3 ms at both. Sixteen times the design is held to under
    # four times the drawing, a margin wide enough for a busy machine and far below the scan.
    small = driftspec.Workspace(classes(tmp_path / "small", 100))
    large = driftspec.Workspace(classes(tmp_path / "large", 1600))
    assert small.render("CL_M0", "svg") == large.render("CL_M0", "svg")  # the same drawing in both
    few, many = fastest_drawing(small), fastest_drawing(large)
    assert many < 4 * few, f"one diagram: {few * 1e6:.0f} us among 100 modules, {many * 1e6:.0f} us among 1,600"
