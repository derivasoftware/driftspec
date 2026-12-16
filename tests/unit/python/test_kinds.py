"""The classes driftdomain generates from the driftspec domain (DS-1170), each built and checked against KINDS: a
domain that adds or drops a kind fails test_every_generated_class_is_covered until __covers__ follows it."""

from enum import Enum

import pytest

pytest.importorskip(
    "pydantic", reason="driftspec.kinds needs pydantic 2, the extra driftspec[typed]"
)
from driftspec import kinds  # noqa: E402

__covers__ = (
    kinds.DomainEntity,
    kinds.Index,
    kinds.Structure,
    kinds.Box,
    kinds.Package,
    kinds.Module,
    kinds.Requirement,
    kinds.Verification,
    kinds.Constraint,
    kinds.Usecase,
    kinds.Outcome,
    kinds.Classifier,
    kinds.Interface,
    kinds.Callable,
    kinds.Operation,
    kinds.View,
    kinds.Class,
    kinds.Enum,
    kinds.Function,
    kinds.Method,
    kinds.Attribute,
    kinds.Operator,
    kinds.Sequence,
    kinds.Message,
    kinds.Frame,
    kinds.State,
    kinds.Diagram,
    kinds.Rule,
    kinds.Definition,
    kinds.Step,
    kinds.Diagnostic,
    kinds.Deployment,
)


def first(annotation):
    """A value of the type: an enum's first member's text, else a text."""
    return (
        next(iter(annotation)).value
        if isinstance(annotation, type) and issubclass(annotation, Enum)
        else "x"
    )


def made(cls):
    """An instance of a concrete class with only what it needs."""
    needed = {
        n: first(f.annotation)
        for n, f in cls.model_fields.items()
        if f.is_required() and n != "id"
    }
    return cls.model_validate({"id": f"{cls.__name__}-1", **needed})


class TestKinds:
    def test_every_generated_class_is_covered(self):
        assert set(__covers__) == {
            kinds.DomainEntity,
            kinds.Index,
            *kinds.KINDS.values(),
        }

    def test_each_concrete_class_is_built_and_each_abstract_one_refused(self):
        for qname, cls in kinds.KINDS.items():
            assert cls.dd_kind == qname and qname.startswith("driftspec:")
            if cls.dd_abstract:
                with pytest.raises(TypeError, match="is abstract"):
                    cls(id="a")
            else:
                assert (
                    made(cls).id == f"{cls.__name__}-1"
                    and cls.model_json_schema()["title"] == cls.__name__
                )

    def test_an_index_follows_refs_and_lists_the_ids_it_has_none_of(self):
        requirement = kinds.Requirement(id="REQ-1")
        verification = kinds.Verification(id="VER-1", verifies=["REQ-1", "REQ-9"])
        index = kinds.Index([requirement, verification])
        assert (
            kinds.Index.of(verification) is index and index.get("REQ-1") is requirement
        )
        assert verification.verifies == (requirement,) and requirement.verified_by == (
            verification,
        )
        assert (
            index.open == {"REQ-9"}
            and index.one("REQ-9") is None
            and index.many(["REQ-9"]) == ()
        )

    def test_entities_are_equal_by_kind_and_fields_and_frozen(self):
        a = kinds.Requirement(id="REQ-1", title="t")
        assert a == kinds.Requirement(id="REQ-1", title="t") and hash(a) == hash(
            kinds.Requirement(id="REQ-1")
        )
        with pytest.raises(Exception):
            a.title = "u"
