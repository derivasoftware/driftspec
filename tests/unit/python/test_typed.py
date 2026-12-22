"""driftspec.typed's parts over records written for the purpose (DS-1170, DS-1366): what the engine hands Python, typed."""

import importlib.metadata
import importlib.util

import pytest

pytest.importorskip(
    "driftspec_kinds",
    reason="driftspec.typed needs the wheel driftspec-kinds, the extra driftspec[typed]",
)
import driftspec  # noqa: E402
from driftspec import kinds, typed  # noqa: E402
from driftspec._shapes import SHAPES  # noqa: E402

__covers__ = (
    typed.Typing,
    typed.Fields,
    typed.TypedModel,
    typed.Mapped,
    typed.missing,
    typed.another_version,
    typed.records,
    typed.typed,
    typed.load,
)

RECORDS = {
    "entities": [
        {
            "id": "p@m::C",
            "kind": "class",
            "name": "C",
            "fields": {"stereotypes": "equatable"},
        },
        {
            "id": "p@m::C::f",
            "kind": "method",
            "name": "f",
            "flags": ["static"],
            "fields": {
                "visibility": "-",
                "params": "x: int, y: map<a, b>",
                "escape.E": "g",
            },
        },
        {
            "id": "REQ-1",
            "kind": "requirement",
            "name": "REQ-1",
            "fields": {"tags": "a, b"},
        },
        {
            "id": "S",
            "kind": "state",
            "name": "S",
            "fields": {"rules": [{"state": "On", "literals": [{"left": "x"}]}]},
        },
    ],
    "relations": [
        {"kind": "contains", "from": "p@m::C", "to": "p@m::C::f"},
        {"kind": "satisfies", "from": "p@m::C", "to": "REQ-1"},
        {"kind": "satisfies", "from": "p@m::C", "to": "REQ-1"},
        {"kind": "behaviour-of", "from": "S", "to": "p@m::C"},
        {"kind": "unknown-kind", "from": "S", "to": "p@m::C"},
    ],
}


class TestTypedParts:
    def test_typing_relates_each_target_once_under_the_ref_that_holds_it(self):
        t = typed.Typing(RECORDS)
        assert t.refs["p@m::C"] == {"methods": ["p@m::C::f"], "satisfies": ["REQ-1"]}
        assert t.refs["S"]["behaviour-of"] == ["p@m::C"]

    def test_an_entity_is_an_instance_of_its_kind_and_what_no_member_holds(self):
        instance, dropped = typed.Typing(RECORDS).entity(RECORDS["entities"][3])
        assert instance["kind"] == "driftspec:logic.state" and instance["name"] == "S"
        assert instance["refs"] == {"behaviour-of": ["driftspec:p@m::C"]}
        assert dropped == ["unknown-kind"]

    def test_lists_split_at_the_commas_outside_brackets(self):
        assert typed.Typing.top_level("a, map<b, c>, d") == ["a", "map<b, c>", "d"]
        assert typed.Typing.top_level("f() -> int, g") == ["f() -> int", "g"]
        assert typed.Typing.top_level("") == []

    def test_parameters_are_the_engines_records_or_the_texts_parts(self):
        assert typed.Typing.parameters({"param_records": [{"name": "a"}]}) == [
            {"name": "a"}
        ]
        assert typed.Typing.parameters({"params": "x: int, y"}) == [
            {"name": "x", "type": "int"},
            {"name": "y"},
        ]

    def test_fields_convert_each_value_as_the_kind_types_it(self):
        fields = typed.Fields(SHAPES["method"])
        data: dict = {}
        assert (
            fields.put(data, "visibility", "#", {})
            and data["visibility"] == "protected"
        )
        assert fields.put(data, "fails", "A, B", {}) and data["fails"] == ["A", "B"]
        assert fields.put(data, "escape.E", "g", {}) and data["escape"] == {"E": "g"}
        assert not fields.put(data, "nothing", "x", {})
        refs: dict = {}
        assert fields.ref(refs, "satisfies", ["R"]) == []
        assert refs == {"satisfies": ["driftspec:R"]}
        assert fields.ref(refs, "nothing", ["R"]) is None
        assert typed.Fields.typed("int", "3") == 3
        assert typed.Fields.typed("value", ["x"]) == ["x"]

    def test_a_typed_model_gives_entities_by_id_and_class(self):
        model = typed.typed(
            {"entities": RECORDS["entities"][:3], "relations": RECORDS["relations"][:3]}
        )
        c, r = model.get("p@m::C"), model.get("REQ-1")
        assert isinstance(c, kinds.Class) and model.of(kinds.Callable) == (
            model.get("p@m::C::f"),
        )
        assert list(c.satisfies) == [r] and r.tags == ("a", "b")
        assert model.get("nothing") is None

    def test_the_store_is_given_the_records_as_they_are_with_no_json_between(
        self, monkeypatch
    ):
        given = []

        class Store:
            def load(self, document):
                given.append(document)

        monkeypatch.setattr(typed.kinds, "Store", Store)
        typed.Typing(RECORDS).store()
        (document,) = given
        assert document["ir"] == "dd-ir/0"
        assert [i["name"] for i in document["instances"]] == [
            e["id"] for e in RECORDS["entities"]
        ]

    def test_a_ref_reaches_an_entity_whose_id_has_a_colon(self):
        """dd reads what is before a name's one colon as a domain: diagram:W is no W of a domain called diagram."""
        records = {
            "entities": [
                {"id": "diagram:W", "kind": "diagram", "name": "W"},
                {"id": "diagram:W::1", "kind": "step", "name": "one"},
            ],
            "relations": [
                {"kind": "contains", "from": "diagram:W", "to": "diagram:W::1"},
                {"kind": "shows", "from": "diagram:W::1", "to": "diagram:W"},
            ],
        }
        model = typed.typed(records)
        walk, step = model.get("diagram:W"), model.get("diagram:W::1")
        assert list(walk.steps) == [step] and step.shows == walk

    def test_load_types_a_workspace(self):
        tm = typed.load(
            {"a.ds": "package p {\n  module m {\n    class C { }\n  }\n}\n"}
        )
        assert isinstance(tm, typed.TypedModel) and tm.of(kinds.Class)

    def test_a_ref_of_one_given_more_targets_keeps_the_first_and_drops_the_rest(self):
        records = {
            "entities": RECORDS["entities"],
            "relations": [
                {"kind": "behaviour-of", "from": "S", "to": "p@m::C"},
                {"kind": "behaviour-of", "from": "S", "to": "REQ-1"},
            ],
        }
        instance, dropped = typed.Typing(records).entity(RECORDS["entities"][3])
        assert instance["refs"]["behaviour-of"] == ["driftspec:p@m::C"]
        assert dropped == ["behaviour-of REQ-1"]

    def test_records_give_a_models_entities_and_relations_as_the_engine_writes_them_on_every_pass(
        self,
    ):
        """DS-1239: typed() reads a model's own objects in the records' shape, made as they are read."""
        from types import SimpleNamespace as Obj

        entities = {
            e["id"]: Obj(
                id=e["id"],
                kind=e["kind"],
                name=e["name"],
                fields=e["fields"],
                flags=tuple(e.get("flags", ())),
            )
            for e in RECORDS["entities"]
        }
        relations = [
            Obj(kind=r["kind"], source=r["from"], target=r["to"])
            for r in RECORDS["relations"]
        ]
        read = typed.records(Obj(entities=entities, relations=relations))
        assert list(read["entities"]) == list(
            read["entities"]
        )  # a Mapped is read again on every pass
        assert [r["id"] for r in read["entities"]] == [
            e["id"] for e in RECORDS["entities"]
        ]
        assert list(read["relations"]) == [
            {"kind": r["kind"], "from": r["from"], "to": r["to"]}
            for r in RECORDS["relations"]
        ]

    def test_a_driftspec_kinds_of_another_version_is_refused_saying_what_to_upgrade(
        self, monkeypatch
    ):
        """An upgrade of driftspec alone: its store may not take what this one gives it (DS-1378)."""
        monkeypatch.setattr(importlib.metadata, "version", lambda name: "0.0.1")
        assert typed.another_version() == "0.0.1"
        spec = importlib.util.find_spec("driftspec.typed")
        with pytest.raises(ImportError) as refused:
            spec.loader.exec_module(importlib.util.module_from_spec(spec))
        assert str(refused.value) == (
            f"driftspec {driftspec.__version__} needs driftspec-kinds {driftspec.__version__}, and 0.0.1 is installed: "
            "pip install --upgrade driftspec driftspec-kinds"
        )

    def test_a_driftspec_kinds_of_this_version_or_with_no_wheel_is_taken(
        self, monkeypatch
    ):
        monkeypatch.setattr(
            importlib.metadata, "version", lambda name: driftspec.__version__
        )
        assert typed.another_version() is None

        def none(name):
            raise importlib.metadata.PackageNotFoundError(name)

        monkeypatch.setattr(importlib.metadata, "version", none)
        assert typed.another_version() is None

    def test_the_classes_of_another_domain_are_told_by_what_they_lack(self):
        """An extra left behind by an upgrade of driftspec alone is refused at import, not read with fields missing."""
        assert typed.missing(SHAPES) == []
        method = SHAPES["method"]
        other = {
            "gone": {"kind": "driftspec:logic.gone", "fields": {}, "refs": {}},
            "method": {**method, "fields": {**method["fields"], "new-one": "value"}},
        }
        assert typed.missing(other) == [
            "driftspec:logic.gone",
            "driftspec:structure.members.method.new-one",
        ]
