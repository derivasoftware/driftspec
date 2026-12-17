"""driftspec.typed's parts over records written for the purpose (DS-1170): what the engine hands Python, typed."""

import pytest

pytest.importorskip(
    "pydantic", reason="driftspec.typed needs pydantic 2, the extra driftspec[typed]"
)
from driftspec import kinds, typed  # noqa: E402

__covers__ = (
    typed.TypedState,
    typed.Typing,
    typed.Fields,
    typed.TypedModel,
    typed.Mapped,
    typed.records,
    typed.keyword,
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

    def test_an_entity_is_its_class_its_data_and_what_no_field_holds(self):
        cls, data, dropped = typed.Typing(RECORDS).entity(RECORDS["entities"][3])
        assert (
            cls is typed.TypedState
            and data["behaviour_of_id"] == "p@m::C"
            and dropped == ["unknown-kind"]
        )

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

    def test_fields_convert_each_value_as_the_field_types_it(self):
        fields = typed.Fields(kinds.Method)
        data: dict = {}
        assert (
            fields.put(data, "visibility", "#", {})
            and data["visibility"] == "protected"
        )
        assert fields.put(data, "fails", "A, B", {}) and data["fails"] == ["A", "B"]
        assert fields.put(data, "escape.E", "g", {}) and data["escape"] == {"E": "g"}
        assert not fields.put(data, "nothing", "x", {})
        assert fields.ref(data, "satisfies", ["R"]) == [] and data["satisfies_ids"] == (
            "R",
        )
        assert fields.ref(data, "nothing", ["R"]) is None
        assert (
            typed.Fields.how(int) == typed.Fields.INT
            and typed.Fields.typed(typed.Fields.INT, "3") == 3
        )
        assert typed.Fields.inner(int | None) is int and typed.Fields.typed(
            typed.Fields.PLAIN, ["x"]
        ) == ["x"]

    def test_a_typed_model_gives_entities_by_id_and_class(self):
        model = typed.typed(
            {"entities": RECORDS["entities"][:3], "relations": RECORDS["relations"][:3]}
        )
        c = model.get("p@m::C")
        assert isinstance(c, kinds.Class) and model.of(kinds.Callable) == (
            model.get("p@m::C::f"),
        )
        assert c.satisfies == (model.get("REQ-1"),) and model.get("REQ-1").tags == (
            "a",
            "b",
        )
        assert (
            typed.TypedState.model_fields["rules"].annotation
            != kinds.State.model_fields["rules"].annotation
        )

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
        _, data, dropped = typed.Typing(records).entity(RECORDS["entities"][3])
        assert data["behaviour_of_id"] == "p@m::C" and dropped == ["behaviour-of REQ-1"]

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
        assert typed.typed(read).entities == typed.typed(RECORDS).entities

    def test_keyword_refuses_two_kinds_of_one_last_word(self):
        table = {"d:a.item": kinds.Class, "d:b.item": kinds.Method}
        with pytest.raises(
            ValueError, match="d:b.item and driftspec:.* are both ds's keyword item"
        ):
            typed.keyword(table)
        assert typed.keyword({"d:a.item": kinds.Class})["item"] is kinds.Class
        assert (
            typed.Typing.CLASSES["method"] is kinds.Method
            and typed.Typing.CLASSES["state"] is typed.TypedState
        )

    def test_visibility_is_read_as_the_generated_enum_names_it(self):
        assert typed.Fields.how(kinds.StructureVisibility) != typed.Fields.how(str)
