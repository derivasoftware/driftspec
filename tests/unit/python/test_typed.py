"""driftspec.typed's parts over records written for the purpose (DS-1170): what the engine hands Python, typed."""
import pytest

pytest.importorskip("pydantic", reason="driftspec.typed needs pydantic 2, the extra driftspec[typed]")
from driftspec import kinds, typed  # noqa: E402

__covers__ = (typed.TypedState, typed.Typing, typed.Fields, typed.TypedModel, typed.typed, typed.load)

RECORDS = {
    "entities": [
        {"id": "p@m::C", "kind": "class", "name": "C", "fields": {"stereotypes": "equatable"}},
        {"id": "p@m::C::f", "kind": "method", "name": "f", "flags": ["static"],
         "fields": {"visibility": "-", "params": "x: int, y: map<a, b>", "escape.E": "g"}},
        {"id": "REQ-1", "kind": "requirement", "name": "REQ-1", "fields": {"tags": "a, b"}},
        {"id": "S", "kind": "state", "name": "S", "fields": {"rules": [{"state": "On", "literals": [{"left": "x"}]}]}},
    ],
    "relations": [{"kind": "contains", "from": "p@m::C", "to": "p@m::C::f"},
                  {"kind": "satisfies", "from": "p@m::C", "to": "REQ-1"},
                  {"kind": "satisfies", "from": "p@m::C", "to": "REQ-1"},
                  {"kind": "behaviour-of", "from": "S", "to": "p@m::C"},
                  {"kind": "unknown-kind", "from": "S", "to": "p@m::C"}],
}


class TestTypedParts:
    def test_typing_relates_each_target_once_under_the_ref_that_holds_it(self):
        t = typed.Typing(RECORDS)
        assert t.refs["p@m::C"] == {"methods": ["p@m::C::f"], "satisfies": ["REQ-1"]}
        assert t.refs["S"]["behaviour-of"] == ["p@m::C"]

    def test_an_entity_is_its_class_its_data_and_what_no_field_holds(self):
        cls, data, dropped = typed.Typing(RECORDS).entity(RECORDS["entities"][3])
        assert cls is typed.TypedState and data["behaviour_of_id"] == "p@m::C" and dropped == ["unknown-kind"]

    def test_lists_split_at_the_commas_outside_brackets(self):
        assert typed.Typing.top_level("a, map<b, c>, d") == ["a", "map<b, c>", "d"]
        assert typed.Typing.top_level("f() -> int, g") == ["f() -> int", "g"]
        assert typed.Typing.top_level("") == []

    def test_parameters_are_the_engines_records_or_the_texts_parts(self):
        assert typed.Typing.parameters({"param_records": [{"name": "a"}]}) == [{"name": "a"}]
        assert typed.Typing.parameters({"params": "x: int, y"}) == [{"name": "x", "type": "int"}, {"name": "y"}]

    def test_fields_convert_each_value_as_the_field_types_it(self):
        fields = typed.Fields(kinds.Method)
        data: dict = {}
        assert fields.put(data, "visibility", "#", {}) and data["visibility"] == "protected"  # the domain's from DS-1203
        assert fields.put(data, "fails", "A, B", {}) and data["fails"] == ["A", "B"]
        assert fields.put(data, "escape.E", "g", {}) and data["escape"] == {"E": "g"}
        assert not fields.put(data, "nothing", "x", {})
        assert fields.ref(data, "satisfies", ["R"]) and data["satisfies_ids"] == ("R",)
        assert not fields.ref(data, "nothing", ["R"])
        assert typed.Fields.how(int) == typed.Fields.INT and typed.Fields.typed(typed.Fields.INT, "3") == 3
        assert typed.Fields.inner(int | None) is int and typed.Fields.typed(typed.Fields.PLAIN, ["x"]) == ["x"]

    def test_a_typed_model_gives_entities_by_id_and_class(self):
        model = typed.typed({"entities": RECORDS["entities"][:3], "relations": RECORDS["relations"][:3]})
        c = model.get("p@m::C")
        assert isinstance(c, kinds.Class) and model.of(kinds.Callable) == (model.get("p@m::C::f"),)
        assert c.satisfies == (model.get("REQ-1"),) and model.get("REQ-1").tags == ("a", "b")
        assert typed.TypedState.model_fields["rules"].annotation != kinds.State.model_fields["rules"].annotation

    def test_load_types_a_workspace(self):
        tm = typed.load({"a.ds": "package p {\n  module m {\n    class C { }\n  }\n}\n"})
        assert isinstance(tm, typed.TypedModel) and tm.of(kinds.Class)
