"""One Workspace used from several threads at once (DS-773): no call fails, and each answers as one state of the files says."""

from __future__ import annotations

import gc
import sys
import threading

import driftspec
import pytest

__verifies__ = ("VER-00740-1",)


def design(classes: int) -> dict[str, str]:
    """A design of that many classes: large enough for two calls to be inside the engine at once."""
    body = []
    for c in range(classes):
        body.append(
            f"    class K{c:04}{f' : K{c - 1:04}' if c % 20 else ''} {{\n      + id: int\n      + run(n: int) -> int\n    }}"
        )
    diagram = "diagram D {\n  kind: class\n  include: p@m\n}\n"
    return {
        "a.ds": "package p {\n  module m {\n" + "\n".join(body) + "\n  }\n}\n",
        "d.ds": diagram,
    }


SMALL, LARGE = design(60), design(120)

READS = {
    "members": lambda w: w.members("p@m"),
    "children": lambda w: w.children("p@m"),
    "parent": lambda w: w.parent("p@m::K0007"),
    "find": lambda w: w.find("p@m::K0007"),
    "places": lambda w: w.places("p@m::K0007"),
    "touching": lambda w: w.touching("p@m::K0007"),
    "model": lambda w: len(w.model().entities),
    "report": lambda w: w.report().counts,
    "render": lambda w: w.render("D", "text"),
    "export": lambda w: w._native.export(),
}


def together(works, seconds_to_wait: float = 120.0) -> None:
    """Every piece of work on a thread of its own, started at once; the first failure is raised, and one that does not end fails."""
    gate, failures = threading.Barrier(len(works)), []

    def body(work):
        try:
            gate.wait()
            work()
        except BaseException as failure:  # noqa: BLE001 - told to the thread that waits
            failures.append(failure)

    threads = [
        threading.Thread(target=body, args=(work,), daemon=True) for work in works
    ]
    for thread in threads:
        thread.start()
    for thread in threads:
        thread.join(seconds_to_wait)
    assert not [t for t in threads if t.is_alive()], "a call did not come back"
    if failures:
        raise failures[0]


COLLECTS_BETWEEN_BYTECODES = sys.version_info >= (3, 12)


def inside_a_description(workspace, call) -> list:
    """What `call` gave, made by a finalizer that Python runs while the workspace describes its model. The collector is
    set to run once a few hundred objects are made: only the description, inside the engine's call, makes that many."""
    gave, request = [], {}

    class Ends:
        def __init__(self):
            self.me = self  # a cycle: only the collector ends it

        def __del__(self):
            try:
                gave.append(call())
            except BaseException as failure:  # noqa: BLE001 - a finalizer's failure is not raised: told instead
                gave.append(failure)

    kept, run = gc.get_threshold(), workspace._native.run
    gc.collect()
    gc.disable()
    Ends()
    gc.set_threshold(300, 1000, 1000)
    try:
        gc.enable()
        run("hand-model", request)
    finally:
        gc.disable()
        gc.set_threshold(*kept)
        gc.enable()
    return gave


class TestWorkspaceThreads:
    def test_threads_that_read_one_workspace_get_what_one_thread_gets(self) -> None:
        alone = driftspec.Workspace(SMALL)
        expected = {name: read(alone) for name, read in READS.items()}
        for _ in range(5):
            shared = driftspec.Workspace(
                SMALL
            )  # fresh: the first questions fill what the engine keeps

            def work():
                for name, read in READS.items():
                    assert read(shared) == expected[name], name

            together([work] * 8)

    def test_reads_and_reloads_at_once_answer_as_one_state_of_the_files(self) -> None:
        states = [
            {name: read(driftspec.Workspace(files)) for name, read in READS.items()}
            for files in (SMALL, LARGE)
        ]
        shared = driftspec.Workspace(SMALL)

        def reading():
            for _ in range(6):
                for name, read in READS.items():
                    assert read(shared) in [state[name] for state in states], name

        def reloading():
            for turn in range(20):
                shared.reload(LARGE if turn % 2 == 0 else SMALL)

        together([reading] * 4 + [reloading] * 2)
        shared.reload(SMALL)
        shared.report()  # the model is read again when a use case runs
        assert {name: read(shared) for name, read in READS.items()} == states[0]

    @pytest.mark.verifies("VER-00742-1")
    def test_a_thread_that_waits_its_turn_keeps_no_other_from_running(self) -> None:
        """No call waits for the workspace holding the GIL: calls that build Python objects meet calls that do not."""
        shared = driftspec.Workspace(LARGE)

        def building():
            for _ in range(15):
                shared.model()

        def asking():
            for _ in range(400):
                shared.members("p@m")

        together([building] * 4 + [asking] * 4)

    @pytest.mark.verifies("VER-00741-1")
    @pytest.mark.skipif(
        COLLECTS_BETWEEN_BYTECODES,
        reason="Python 3.12 collects between bytecodes, never inside a call",
    )
    def test_a_question_asked_inside_a_description_is_answered(self) -> None:
        shared = driftspec.Workspace(LARGE)
        assert inside_a_description(shared, lambda: len(shared.members("p@m"))) == [120]

    @pytest.mark.verifies("VER-00743-1")
    @pytest.mark.skipif(
        COLLECTS_BETWEEN_BYTECODES,
        reason="Python 3.12 collects between bytecodes, never inside a call",
    )
    @pytest.mark.parametrize("call", ["reload", "report"])
    def test_a_load_or_a_use_case_asked_inside_a_description_is_refused(
        self, call: str
    ) -> None:
        shared = driftspec.Workspace(LARGE)
        expected = len(shared.model().entities)

        def asked():
            with pytest.raises(RuntimeError, match="being described"):
                shared.reload(SMALL) if call == "reload" else shared.report()
            return "refused"

        assert inside_a_description(shared, asked) == ["refused"]
        assert (
            len(shared.model().entities) == expected
        )  # and the workspace goes on as it was
