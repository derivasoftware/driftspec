"""The classes of the driftspec domain (DS-1366): those of the native module driftspec_kinds, by their kinds in KINDS,
against what driftspec.typed says each concrete kind holds."""

import keyword
import re

import pytest

pytest.importorskip(
    "driftspec_kinds",
    reason="driftspec.kinds needs the wheel driftspec-kinds, the extra driftspec[typed]",
)
from driftspec import kinds  # noqa: E402
from driftspec._shapes import SHAPES  # noqa: E402

__covers__ = (kinds,)


def member(name):
    """The Python name of a field: its .dd name, a keyword with an underscore after it."""
    out = re.sub(r"[^A-Za-z0-9_]", "_", name)
    return out + "_" if keyword.iskeyword(out) else out


class TestKinds:
    def test_every_concrete_kind_has_its_class_and_each_of_its_fields(self):
        store = kinds.Store()
        for word, shape in SHAPES.items():
            cls = kinds.KINDS[shape["kind"]]
            assert getattr(kinds, cls.__name__) is cls
            entity = cls(store, f"{word}-1")
            assert entity.name == f"{word}-1" and isinstance(entity, kinds.Entity)
            for field in shape["fields"]:
                getattr(entity, member(field))
        assert len(store.entities()) == len(SHAPES)

    def test_a_kinds_class_derives_from_its_parents(self):
        assert issubclass(kinds.Method, kinds.Callable)
        assert issubclass(kinds.Class, kinds.Classifier)
        assert not issubclass(kinds.Requirement, kinds.Structure)

    def test_a_ref_and_its_inverse_give_the_entities(self):
        store = kinds.Store()
        requirement = kinds.Requirement(store, "REQ-1")
        verification = kinds.Verification(store, "VER-1", verifies=[requirement])
        assert list(verification.verifies) == [requirement]
        assert requirement.verified_by == (verification,)
