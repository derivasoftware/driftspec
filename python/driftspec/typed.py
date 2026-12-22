"""A loaded model's entities as the classes of the driftspec domain (DS-1170, DS-1366): driftspec.kinds.

    import driftspec
    typed = driftspec.load("design/").typed()      # or driftspec.typed.load("design/")
    for method in typed.of(driftspec.kinds.Method):
        method.label, method.visibility, method.params
    requirement = typed.get("REQ-00086-1")
    requirement.verified_by                         # the verifications that name it, typed

It needs the wheel driftspec-kinds, the extra driftspec[typed]; import driftspec and load() need nothing. The records the
engine hands Python become one dd-ir/0 document, loaded whole into the domain's C++ store: each entity of the kind its
keyword names, its fields as the domain types them, its relations as the refs that hold them.
"""

from __future__ import annotations

import importlib.metadata
import keyword
import re
from collections.abc import Iterable, Iterator, Mapping
from typing import Any, TypeVar

from . import __version__, kinds
from ._shapes import SHAPES

E = TypeVar("E", bound=kinds.Entity)


class Typing:
    """How ds's records become the domain's instances: the kind each keyword names, each field as the domain types it,
    each relation the domain holds as a ref under that ref's name."""

    # the kinds whose written name a field of the domain holds (driftdomain's mapping, written_name)
    WRITTEN = {"method": "label", "step": "label"}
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
        self.fields: dict[str, Fields] = {k: Fields(s) for k, s in SHAPES.items()}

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

    def entity(self, e: Mapping) -> tuple[dict, list[str]]:
        """The record as a dd-ir/0 instance, and what of the record no member of its kind holds."""
        fields = self.fields[e["kind"]]
        attributes: dict = {}
        refs: dict = {}
        if e["kind"] in self.WRITTEN:
            attributes[self.WRITTEN[e["kind"]]] = e.get("name", "")
        dropped = [
            f
            for f, v in e.get("fields", {}).items()
            if not fields.put(attributes, f, v, e.get("fields", {}))
        ]
        dropped += [
            flag
            for flag in e.get("flags", ())
            if not fields.put(attributes, flag, True, {})
        ]
        for ref, targets in self.refs.get(e["id"], {}).items():
            left = fields.ref(refs, ref, targets)
            if left is None:
                dropped.append(ref)
            dropped += [
                f"{ref} {t}" for t in left or ()
            ]  # a ref of one that ds gives more targets
        instance = {
            "kind": fields.kind,
            "name": e["id"],
            "attributes": attributes,
            "refs": refs,
        }
        return instance, dropped

    def store(self) -> kinds.Store:
        """Every entity of the records, in a store of the domain."""
        document = {
            "ir": "dd-ir/0",
            "workspace": "driftspec",
            "instances": [self.entity(e)[0] for e in self.records["entities"]],
        }
        store = kinds.Store()
        store.load(document)
        return store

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


class Fields:
    """What one kind holds, by the names ds writes (the .dd names): its shape, and how ds's value becomes what each
    field holds."""

    # ds writes a visibility as its sign, the domain's enum names it
    VISIBILITY = {"+": "public", "-": "private", "#": "protected"}
    # an instance's own names open with their domain, or diagram:HLD would be HLD of a domain called diagram
    DOMAIN = "driftspec:"

    def __init__(self, shape: Mapping):
        self.kind: str = shape["kind"]
        self.by: dict[str, str] = shape["fields"]
        self.refs: dict[str, str] = shape["refs"]

    def put(
        self, attributes: dict, written: str, value: object, fields: Mapping
    ) -> bool:
        """Puts one of ds's fields into attributes as the kind types it; False when no field of the kind holds it."""
        if written == "param_records" or (written == "params" and "params" in self.by):
            attributes["params"] = Typing.parameters(fields)
            return True
        form = self.by.get(written)
        if form is not None:
            attributes[written] = self.typed(form, value)
            return True
        for sep in (
            ".",
            " ",
        ):  # a family: local.x, escape.X, exit 0 is the map of its name, keyed by the rest
            family, at, key = written.partition(sep)
            if at and self.by.get(family) == "map":
                attributes.setdefault(family, {})[key] = value
                return True
        return False

    def ref(self, refs: dict, name: str, targets: list[str]) -> list[str] | None:
        """Puts a ref's targets into refs, the first alone when it names one. Gives the targets it left out, or None
        when the kind has no ref of that name."""
        form = self.refs.get(name)
        if form is None:
            return None
        kept = targets[:1] if form == "one" else targets
        refs[name] = [self.DOMAIN + t for t in kept]
        return targets[len(kept) :]

    @staticmethod
    def typed(form: str, value: object) -> object:
        """A value of ds as the field holds it: a list's or a set's text as its parts, an int's text as the int, a
        visibility's sign as its name."""
        if not isinstance(value, str) or form in ("value", "map"):
            return value
        if form == "list":
            return Typing.top_level(value)
        if form == "int":
            return int(value)
        return Fields.VISIBILITY.get(value, value)


def missing(shapes: Mapping[str, Mapping]) -> list[str]:
    """The kinds and the fields of the shapes that the installed classes have none of: a driftspec-kinds of another
    domain than this driftspec's."""
    out = []
    for shape in shapes.values():
        cls = kinds.KINDS.get(shape["kind"])
        if cls is None:
            out.append(shape["kind"])
            continue
        for field in shape["fields"]:
            name = re.sub(r"[^A-Za-z0-9_]", "_", field)
            if not hasattr(cls, name + "_" if keyword.iskeyword(name) else name):
                out.append(f"{shape['kind']}.{field}")
    return out


def another_version() -> str | None:
    """The version of the installed driftspec-kinds when it is not this driftspec's, else None: the two are published
    together, and the extra cannot name the version (DS-1378). A module on the path with no wheel tells none."""
    try:
        installed = importlib.metadata.version("driftspec-kinds")
    except importlib.metadata.PackageNotFoundError:
        return None
    return None if installed == __version__ else installed


if other := another_version():
    raise ImportError(
        f"driftspec {__version__} needs driftspec-kinds {__version__}, and {other} is installed: "
        "pip install --upgrade driftspec driftspec-kinds"
    )
if apart := missing(SHAPES):
    raise ImportError(
        f"the driftspec-kinds installed is not this driftspec's (it lacks {', '.join(apart[:3])}): "
        "pip install --upgrade driftspec driftspec-kinds"
    )


class TypedModel:
    """A loaded model's entities as the domain's classes, by their ids, their refs and inverses giving the entities
    they name; with the model's findings and relations as the model has them. The findings are ds's: the store's own
    check knows no design read beside this one, and would call each of its names undeclared."""

    def __init__(
        self,
        store: kinds.Store,
        findings: list | None = None,
        relations: list | None = None,
    ):
        self.entities = {e.name: e for e in store.entities()}
        self.findings: list = findings or []
        self.relations: list = relations or []

    def get(self, id: str) -> kinds.Entity | None:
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
    return TypedModel(Typing(records).store(), findings, relations)


def load(source) -> TypedModel:
    """A workspace loaded and typed: driftspec.load(source).typed()."""
    from . import load as load_model

    return load_model(source).typed()
