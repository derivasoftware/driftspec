"""The model as the classes generated from the driftspec domain (DS-1170): driftspec.typed over the engine's records.
Every entity ds reads of its own design and of the examples is an instance of its generated class, each field ds
writes held by a typed field; a field or a value the domain does not declare fails the conformance test, naming the
kind, the field and the workspace (domain drift, fixed in the domain). Skips without pydantic, the extra's."""

import os
import subprocess
import sys

import driftspec
import pytest

pytest.importorskip(
    "pydantic", reason="driftspec.typed needs pydantic 2, the extra driftspec[typed]"
)
from driftspec import kinds, typed  # noqa: E402

ROOT = os.path.dirname(
    os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
)
WORKSPACES = ["design"] + [
    os.path.join("examples", e)
    for e in ("hola", "shop", "lending", "states", "inih", "c-inih")
]


def drift(workspace: str) -> list[str]:
    """What of the workspace's records no generated class holds or validates, one line each."""
    model = driftspec.load(os.path.join(ROOT, workspace))
    records = typed.records(model)
    typing = typed.Typing(records)
    out = []
    for e in records["entities"]:
        if e["kind"] not in typing.CLASSES:
            out.append(f"{workspace}: {e['kind']} has no class")
            continue
        cls, data, dropped = typing.entity(e)
        out += [
            f"{workspace}: {e['kind']}.{f} is held by no field of {cls.__name__}"
            for f in dropped
        ]
        try:
            cls.model_validate(data)
        except (
            Exception
        ) as error:  # pydantic's ValidationError, each of its errors named
            out += [
                f"{workspace}: {e['kind']}.{x['loc'][0]} {x['msg']} ({str(x.get('input'))[:60]})"
                for x in error.errors()
            ]
    return out


class TestTyped:
    @pytest.mark.parametrize("workspace", WORKSPACES)
    def test_every_entity_is_an_instance_of_its_generated_class_each_field_typed(
        self, workspace
    ):
        """REQ-01689-1: ds's own design and the examples conform to the driftspec domain."""
        assert drift(workspace) == []

    def test_a_model_typed_gives_its_entities_by_class_and_by_id_its_refs_followed(
        self,
    ):
        """REQ-01688-1: of() with subclasses, get(), and refs both ways through the model."""
        model = driftspec.load(os.path.join(ROOT, "examples", "shop"))
        tm = model.typed()
        assert tm is model.typed()  # built once and kept
        assert len(tm.entities) == len(model.entities)
        callables = {
            c
            for c in kinds.KINDS.values()
            if issubclass(c, kinds.Callable) and not c.dd_abstract
        }
        assert set(tm.of(kinds.Callable)) == {
            e for c in callables for e in tm.of(c)
        } and tm.of(kinds.Method)
        for e in model.entities.values():
            assert (
                tm.get(e.id).id == e.id
                and tm.get(e.id).dd_kind.rsplit(".", 1)[-1] == e.kind
            )
        verification = next(v for v in tm.of(kinds.Verification) if v.verifies_ids)
        requirement = verification.verifies[0]
        assert (
            isinstance(requirement, kinds.Requirement)
            and verification in requirement.verified_by
        )
        assert tm.findings == model.findings and tm.relations == model.relations

    def test_typing_a_model_leaves_it_equal_to_the_same_model_untyped(self):
        """REQ-00086-1 holds: the typed model kept beside the model is no field of it."""
        source = os.path.join(ROOT, "examples", "lending")
        model = driftspec.load(source)
        model.typed()
        assert model == driftspec.load(source)

    @pytest.mark.parametrize("workspace", WORKSPACES)
    def test_a_model_types_from_its_own_entities_as_from_the_engines_records(
        self, workspace
    ):
        """REQ-01688-1 (DS-1239): the model keeps no copy of the engine's records, and typed() from its own entities
        and relations gives the entities that typing the engine's records gives, each equal."""
        source = os.path.join(ROOT, workspace)
        model = driftspec.load(source)
        assert "_records" not in model.__dict__
        _outcome, built, _message = driftspec.Workspace(source)._native.run(
            "hand-model", {}
        )
        assert model.typed().entities == typed.typed(built).entities

    def test_typed_load_is_load_then_typed(self):
        source = os.path.join(ROOT, "examples", "lending")
        assert set(typed.load(source).entities) == set(driftspec.load(source).entities)

    def test_a_states_rules_are_held_untyped(self):
        """REQ-01688-1: rules nest literals, which dd cannot type yet (DS-1214)."""
        tm = driftspec.load(os.path.join(ROOT, "examples", "states")).typed()
        state = next(s for s in tm.of(kinds.State) if s.rules)
        assert isinstance(state, typed.TypedState) and isinstance(
            state.rules[0]["literals"], list
        )

    def test_lists_signs_families_and_parameters_are_written_as_the_domain_types_them(
        self,
    ):
        records = {
            "entities": [
                {
                    "id": "p@m::C::f",
                    "kind": "method",
                    "name": "f",
                    "flags": ["static"],
                    "fields": {
                        "visibility": "-",
                        "types": "a, map<b, c>",
                        "params": "x: int",
                        "escape.E": "g",
                        "fails": "E",
                    },
                },
                {"id": "p@m::C", "kind": "class", "name": "C", "fields": {}},
            ],
            "relations": [{"kind": "contains", "from": "p@m::C", "to": "p@m::C::f"}],
        }
        tm = typed.typed(records)
        f, c = tm.get("p@m::C::f"), tm.get("p@m::C")
        assert (f.label, f.visibility, f.types, f.params) == (
            "f",
            kinds.StructureVisibility.PRIVATE,
            ("a", "map<b, c>"),
            ({"name": "x", "type": "int"},),
        )
        assert (f.escape, f.fails, f.static) == ({"E": "g"}, ("E",), True)
        assert c.methods == (f,) and f.holder == (c,)

    def test_without_pydantic_typed_names_the_extra_to_install(self):
        code = "import sys; sys.modules['pydantic'] = None\ntry:\n import driftspec.typed\nexcept ImportError as e:\n print(e)"
        run = subprocess.run(
            [sys.executable, "-c", code],
            capture_output=True,
            text=True,
            env=dict(os.environ),
        )
        assert "pip install 'driftspec[typed]'" in run.stdout, run.stdout + run.stderr
        plain = subprocess.run(
            [
                sys.executable,
                "-c",
                "import sys; sys.modules['pydantic'] = None\nimport driftspec; "
                "print(len(driftspec.load({'a.ds': 'package p { }'}).entities))",
            ],
            capture_output=True,
            text=True,
            env=dict(os.environ),
        )
        assert plain.stdout.strip() == "1", plain.stderr
