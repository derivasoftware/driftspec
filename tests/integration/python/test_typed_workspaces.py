"""The model as the classes of the driftspec domain (DS-1170, DS-1366): driftspec.typed over the engine's records.
Every entity ds reads of its own design and of the examples is an instance of its kind's class, each field ds writes
held by a typed field; a field or a value the domain does not declare fails the conformance test, naming the kind, the
field and the workspace (domain drift, fixed in the domain). Skips without the wheel driftspec-kinds, the extra's."""

import os
import subprocess
import sys

import driftspec
import pytest

pytest.importorskip(
    "driftspec_kinds",
    reason="driftspec.typed needs the wheel driftspec-kinds, the extra driftspec[typed]",
)
from driftspec import kinds, typed  # noqa: E402
from driftspec._shapes import SHAPES  # noqa: E402

__verifies__ = ("VER-01688-1",)

ROOT = os.path.dirname(
    os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
)
WORKSPACES = ["design"] + [
    os.path.join("examples", e)
    for e in ("hola", "shop", "lending", "states", "inih", "c-inih")
]


def drift(workspace: str) -> list[str]:
    """What of the workspace's records the domain does not hold or does not declare, one line each."""
    model = driftspec.load(os.path.join(ROOT, workspace))
    typing = typed.Typing(typed.records(model))
    out = [
        f"{workspace}: {e['kind']}.{f} is held by no member of its kind"
        for e in typing.records["entities"]
        for f in typing.entity(e)[1]
    ]
    # the domain's own checks over the entities: a value of another type, a ref to another kind. E-RULE-UNKNOWN is left
    # out: a rule names driftcore's design, which is not loaded here
    return out + [
        f"{workspace}: {f.code} {f.message}"
        for f in typing.store().check()
        if f.code != "E-RULE-UNKNOWN"
    ]


def held(model: typed.TypedModel) -> dict:
    """What every entity of a typed model holds, by id: each member's value, an entity by its name."""

    def plain(value):
        if isinstance(value, kinds.Entity):
            return value.name
        if isinstance(value, kinds.Refs | tuple):
            return [plain(v) for v in value]
        return value

    return {
        i: (type(e), {m: plain(getattr(e, m)) for m in dir(type(e)) if m[0] != "_"})
        for i, e in model.entities.items()
    }


class TestTyped:
    @pytest.mark.verifies("VER-01689-1")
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
            if issubclass(c, kinds.Callable) and c is not kinds.Callable
        }
        assert set(tm.of(kinds.Callable)) == {
            e for c in callables for e in tm.of(c)
        } and tm.of(kinds.Method)
        for e in model.entities.values():
            entity = tm.get(e.id)
            assert entity.name == e.id
            assert type(entity) is kinds.KINDS[SHAPES[e.kind]["kind"]]
        verification = next(v for v in tm.of(kinds.Verification) if v.verifies)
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
        assert held(model.typed()) == held(typed.typed(built))

    def test_typed_load_is_load_then_typed(self):
        source = os.path.join(ROOT, "examples", "lending")
        assert set(typed.load(source).entities) == set(driftspec.load(source).entities)

    def test_a_states_rules_keep_their_literals(self):
        """REQ-01688-1: a rule nests its literals, which dd cannot type yet (DS-1214): they are held as written."""
        tm = driftspec.load(os.path.join(ROOT, "examples", "states")).typed()
        state = next(s for s in tm.of(kinds.State) if s.rules)
        assert state.rules[0]["state"] and state.rules[0]["literals"][0]["left"]

    def test_a_walkthrough_gives_its_steps_and_each_step_what_it_shows(self):
        model = driftspec.load(os.path.join(ROOT, "examples", "shop"))
        tm = model.typed()
        steps = [
            (r.source, r.target)
            for r in model.relations
            if (r.source, r.kind) == ("diagram:WALK_Buy", "contains")
        ]
        walk = tm.get("diagram:WALK_Buy")
        assert steps and [(walk.name, s.name) for s in walk.steps] == steps
        assert any(s.shows for s in walk.steps)

    def test_the_typed_model_gives_ds_findings_and_no_check_of_its_own(self):
        """The domain's check knows no design read beside this one: ds's own findings are the ones to read."""
        tm = driftspec.load(os.path.join(ROOT, "design")).typed()
        assert not [f for f in tm.findings if f.code == "E-RULE-UNKNOWN"]
        assert not hasattr(tm, "check") and not hasattr(tm, "store")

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
            kinds.StructureVisibility.private,
            ("a", "map<b, c>"),
            ({"name": "x", "type": "int"},),
        )
        assert (f.escape, f.fails, f.static) == ({"E": "g"}, ("E",), True)
        assert list(c.methods) == [f] and f.holder == (c,)

    def test_without_the_kinds_wheel_typed_names_the_extra_to_install(self):
        code = "import sys; sys.modules['driftspec_kinds'] = None\ntry:\n import driftspec.typed\nexcept ImportError as e:\n print(e)"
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
                "import sys; sys.modules['driftspec_kinds'] = None\nimport driftspec; "
                "print(len(driftspec.load({'a.ds': 'package p { }'}).entities))",
            ],
            capture_output=True,
            text=True,
            env=dict(os.environ),
        )
        assert plain.stdout.strip() == "1", plain.stderr
