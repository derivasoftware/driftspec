"""A loaded model's entities as the classes generated from the driftspec domain (DS-1170): driftspec.kinds.

    import driftspec
    typed = driftspec.load("design/").typed()      # or driftspec.typed.load("design/")
    for method in typed.of(driftspec.kinds.Method):
        method.label, method.visibility, method.params
    requirement = typed.get("REQ-00086-1")
    requirement.verified_by                         # the verifications that name it, typed

It needs pydantic 2, the extra driftspec[typed]; import driftspec and load() need nothing. The entities are built from
the records the engine hands Python (no JSON), each by the kind its keyword names, its fields typed as the domain types
them and its relations held as the ids its refs name.
"""

from __future__ import annotations

import types
import typing
from collections.abc import Iterable, Iterator, Mapping
from typing import Any, TypeVar

try:
    from . import kinds
    from .kinds import DomainEntity, Index
except ImportError as missing:  # pydantic is the extra's, not the package's
    raise ImportError(
        "driftspec.typed needs pydantic 2: pip install 'driftspec[typed]'"
    ) from missing

E = TypeVar("E", bound=kinds.DomainEntity)


class TypedState(kinds.State):
    """A state machine, its rules untyped: the domain types rules as records of texts, but each rule ds writes holds
    its literals, records themselves, and dd has no nested record type yet (DS-1214, the Owner's to decide). The rest
    of the kind is the generated class's."""

    rules: tuple[dict[str, Any], ...] = ()


class Typing:
    """How one of ds's records becomes the domain's entity: the class its keyword names, each field as the domain types
    it, each relation the domain holds as a ref as the ids that ref names."""

    # ds's kind keyword is the last word of the domain's kind: method is driftspec:structure.members.method
    # filled below, by keyword(), refusing two kinds of one last word
    CLASSES: dict[str, type[DomainEntity]] = {}
    # the kinds whose written name a field of the domain holds (driftdomain's mapping, written_name)
    WRITTEN = {"method": "label", "step": "label"}
    VISIBILITY = {
        "+": "public",
        "-": "private",
        "#": "protected",
    }  # ds writes a visibility as its sign, the domain's enum names it
    # ds's contains, as the domain's ref of that name, by the kinds it joins
    CONTAINS = {
        ("diagram", "step"): "steps",
        ("class", "method"): "methods",
        ("interface", "operation"): "operations",
        ("class", "attribute"): "attributes",
        ("module", "attribute"): "attributes",
    }

    def __init__(self, records: Mapping):
        self.records: Mapping = records
        self.kinds: dict[str, str] = {e["id"]: e["kind"] for e in records["entities"]}
        self.refs: dict[str, dict[str, list[str]]] = self.related()
        self.fields: dict[type, Fields] = {}

    def related(self) -> dict[str, dict[str, list[str]]]:
        """Each entity's relations by the name of the ref that holds them, its targets in ds's order, each once."""
        out: dict[str, dict[str, list[str]]] = {}
        for r in self.records["relations"]:
            source, target = self.kinds.get(r["from"]), self.kinds.get(r["to"])
            if source is None or target is None:
                continue
            name = (
                self.CONTAINS.get((source, target))
                if r["kind"] == "contains"
                else r["kind"]
            )
            if name:
                targets = out.setdefault(r["from"], {}).setdefault(name, [])
                if r["to"] not in targets:
                    targets.append(r["to"])
        return out

    def entity(self, e: Mapping) -> tuple[type[kinds.DomainEntity], dict, list[str]]:
        """The class of the record, the data it is validated from, and what of the record no field of it holds."""
        cls = self.CLASSES[e["kind"]]
        fields = self.fields.get(cls) or self.fields.setdefault(cls, Fields(cls))
        data: dict = {"id": e["id"], "name": e.get("name", "")}
        if e["kind"] in self.WRITTEN:
            data[self.WRITTEN[e["kind"]]] = e.get("name", "")
        dropped = [
            f
            for f, v in e.get("fields", {}).items()
            if not fields.put(data, f, v, e.get("fields", {}))
        ]
        dropped += [
            flag for flag in e.get("flags", ()) if not fields.put(data, flag, True, {})
        ]
        for ref, targets in self.refs.get(e["id"], {}).items():
            left = fields.ref(data, ref, targets)
            if left is None:
                dropped.append(ref)
            dropped += [
                f"{ref} {t}" for t in left or ()
            ]  # a ref of one that ds gives more targets
        return cls, data, dropped

    def entities(self) -> list[kinds.DomainEntity]:
        """Every entity of the records, typed."""
        out = []
        for e in self.records["entities"]:
            cls, data, _ = self.entity(e)
            out.append(cls.model_validate(data))
        return out

    @staticmethod
    def top_level(text: str) -> list[str]:
        """A list's parts, split at the commas outside brackets, so map<text, text> stays one; the > of -> is no
        bracket."""
        if not any(
            c in text for c in "<([{"
        ):  # no brackets, as most lists ds writes: the commas split it
            return [p.strip() for p in text.split(",") if p.strip()]
        parts, depth, start = [], 0, 0
        for i, c in enumerate(text):
            depth += c in "<([{"
            depth -= c in ")]}" or (c == ">" and text[i - 1 : i] != "-")
            if c == "," and depth == 0:
                parts.append(text[start:i])
                start = i + 1
        return [p.strip() for p in parts + [text[start:]] if p.strip()]

    @staticmethod
    def parameters(fields: Mapping) -> list[dict]:
        """A callable's parameters as records: the engine's param_records, else the params text's parts, each a name
        and the type after its colon."""
        if "param_records" in fields:
            return [dict(r) for r in fields["param_records"]]
        out = []
        for part in Typing.top_level(fields.get("params", "")):
            name, colon, type_ = part.partition(":")
            out.append(
                {"name": name.strip(), "type": type_.strip()}
                if colon
                else {"name": part}
            )
        return out


def keyword(table: dict[str, type[DomainEntity]]) -> dict[str, type[DomainEntity]]:
    """Each concrete kind's class by ds's keyword, its last word; two kinds of one last word are refused."""
    out: dict[str, type[DomainEntity]] = {}
    for q, c in table.items():
        if not c.dd_abstract and out.setdefault(q.rsplit(".", 1)[-1], c) is not c:
            raise ValueError(
                f"{q} and {out[q.rsplit('.', 1)[-1]].dd_kind} are both ds's keyword {q.rsplit('.', 1)[-1]}"
            )
    return out | {"state": TypedState}


Typing.CLASSES = keyword(kinds.KINDS)


class Fields:
    """The fields of one generated class, by the name ds writes (the .dd name), each with how ds's value becomes what
    the field holds: worked out once per class."""

    PLAIN, SPLIT, INT, SIGN = range(4)

    def __init__(self, cls: type[kinds.DomainEntity]):
        types_ = {
            n: self.inner(info.annotation) for n, info in cls.model_fields.items()
        }
        self.refs: dict[str, tuple[str, bool]] = {
            key.split("/", 1)[1]: (f, types_[f] is str)
            for key, f in kinds.REFS.get(cls.dd_kind, ())
        }
        held = {f for f, _ in self.refs.values()}
        self.by: dict[str, tuple[str, int]] = {}
        self.families: set[str] = set()
        for name, info in cls.model_fields.items():
            if name in held:
                continue
            written, t = info.alias or name, types_[name]
            self.by[written] = (written, self.how(t))
            if typing.get_origin(t) is dict:
                self.families.add(written)

    @staticmethod
    def how(held: object) -> int:
        """How a value of ds becomes what a field of the type holds."""
        if typing.get_origin(held) in (tuple, frozenset):
            return Fields.SPLIT
        if held is int:
            return Fields.INT
        if held is kinds.StructureVisibility:
            return Fields.SIGN
        return Fields.PLAIN

    def put(self, data: dict, written: str, value: object, fields: Mapping) -> bool:
        """Puts one of ds's fields into data as the class types it; False when no field of the class holds it."""
        if written == "param_records" or (written == "params" and "params" in self.by):
            data["params"] = Typing.parameters(fields)
            return True
        found = self.by.get(written)
        if found is not None:
            data[written] = self.typed(found[1], value)
            return True
        for sep in (
            ".",
            " ",
        ):  # a family: local.x, escape.X, exit 0 is the map of its name, keyed by the rest
            family, at, key = written.partition(sep)
            if at and family in self.families:
                data.setdefault(family, {})[key] = value
                return True
        return False

    def ref(self, data: dict, name: str, targets: list[str]) -> list[str] | None:
        """Puts a ref's targets into data, by the field REFS names for it: the one id of a ref of one, the ids of the
        rest. Gives the targets it left out (a ref of one given more), or None when the kind has no ref of that name."""
        found = self.refs.get(name)
        if found is None:
            return None
        data[found[0]] = targets[0] if found[1] else tuple(targets)
        return list(targets[1:]) if found[1] else []

    @staticmethod
    def inner(annotation: object) -> object:
        """The annotation without its None: str | None is str."""
        args = [a for a in typing.get_args(annotation) if a is not type(None)]
        union = typing.get_origin(annotation) in (typing.Union, types.UnionType)
        return args[0] if union and len(args) == 1 else annotation

    @staticmethod
    def typed(how: int, value: object) -> object:
        """A value of ds as the field holds it: a list's or a set's text as its parts, an int's text as the int, a
        visibility's sign as its name."""
        if not isinstance(value, str) or how == Fields.PLAIN:
            return value
        if how == Fields.SPLIT:
            return Typing.top_level(value)
        if how == Fields.INT:
            return int(value)
        return Typing.VISIBILITY.get(value, value)


class TypedModel:
    """A loaded model's entities as the generated classes, by their ids, bound so their refs and inverses give the
    typed entities they name; with the model's findings and relations as the model has them."""

    def __init__(
        self,
        entities: Iterable[kinds.DomainEntity],
        findings: list | None = None,
        relations: list | None = None,
    ):
        self.index: Index = Index(entities)
        self.entities: dict[str, DomainEntity] = self.index.entities
        self.findings: list = findings or []
        self.relations: list = relations or []

    def get(self, id: str) -> kinds.DomainEntity | None:
        """The entity of the id, or None."""
        return self.entities.get(id)

    def of(self, cls: type[E]) -> tuple[E, ...]:
        """The entities of the class, those of its subclasses included: of(Callable) gives methods and functions."""
        return tuple(e for e in self.entities.values() if isinstance(e, cls))


class Mapped:
    """A collection read through a function, again on every pass: each record is made as it is read and kept by no
    one (DS-1239). record is the function of one item to its record (typed Any: the name Callable is a domain kind's)."""

    def __init__(self, items: Iterable, record: Any):
        self.items, self.record = items, record

    def __iter__(self) -> Iterator[dict]:
        return map(self.record, self.items)


def records(model: Any) -> Mapping:
    """A loaded model's entities and relations in the shape of the records the engine hands Python, read from the
    model's own Entity and Relation objects: typed() needs no second copy of the model kept beside it (DS-1239)."""
    return {
        "entities": Mapped(
            model.entities.values(),
            lambda e: {
                "id": e.id,
                "kind": e.kind,
                "name": e.name,
                "fields": e.fields,
                "flags": e.flags,
            },
        ),
        "relations": Mapped(
            model.relations,
            lambda r: {"kind": r.kind, "from": r.source, "to": r.target},
        ),
    }


def typed(
    records: Mapping, findings: list | None = None, relations: list | None = None
) -> TypedModel:
    """The records the engine hands Python, typed."""
    return TypedModel(Typing(records).entities(), findings, relations)


def load(source) -> TypedModel:
    """A workspace loaded and typed: driftspec.load(source).typed()."""
    from . import load as load_model

    return load_model(source).typed()
