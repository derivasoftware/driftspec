"""driftspec for Python: the engine in process, its model as typed objects.

    import driftspec
    ws = driftspec.Workspace("design/")          # loaded once, kept in the engine ...
    ws.relations_from("p@m::C"); ws.tree("p@m::C::run::sequence"); ws.ask("coupling")
    ws.render("CL_Model", "text")
    model = ws.model()                       # ... and the whole of it, typed, when that is wanted
    model = driftspec.load("design/")            # the same, for one look: a directory or {path: text}
    report = driftspec.check("design/")
    driftspec.expected_at(text, line, column)     # what the grammar takes there
    driftspec.qualify("p@m", "C")                 # how an identity is written, asked of the engine

A workspace is the design's folder (e.g. design/): every .ds file below it is read, as ds reads it, so a
folder that holds more than the design is read whole, and is slower for it.

The engine answers in JSON it writes itself (the shapes of ds export, ds check --json and
ds query --json); this module only reads it into its own types, and computes nothing the engine
knows, so a tool sees the same thing whether it calls Python or the binary.
"""

from __future__ import annotations

import json
import os
from collections.abc import Iterator, Mapping, Sequence
from dataclasses import dataclass, field
from typing import TYPE_CHECKING

from . import _native

if TYPE_CHECKING:  # driftspec.typed needs driftspec-kinds, the extra's: imported when typed() is asked
    from .typed import TypedModel

__version__ = _native.version()  # the engine's, as ds --version says it (DS-278)

Source = str | os.PathLike | Mapping[str, str | bytes]

__all__ = [
    "Location", "FieldPlace", "Entity", "Relation", "Finding", "Model", "Report", "Answer", "Step", "Walked", "Frame", "Tree",
    "Workspace", "files", "read", "load", "check", "expected_at", "render", "page", "qualify", "outer", "box_of",
    "package_of", "behaviour_of", "subject_of", "scenario_of", "without_revision", "severities", "session", "NotImplemented",
]


@dataclass(frozen=True)
class Location:
    file: str
    line: int
    column: int
    end_line: int = 0  # the place right after its last character; 0 when not known (DS-172)
    end_column: int = 0


@dataclass(frozen=True)
class FieldPlace:
    """A field where it is written: the whole of it, from its key to the end of its value, and its value. Columns count
    the file's bytes, from one; the end is the place right after the last."""

    key: str
    location: Location
    value: Location


@dataclass(frozen=True)
class Entity:
    id: str
    kind: str
    name: str
    scope: str
    location: Location
    fields: Mapping[str, str] = field(default_factory=dict)
    flags: tuple[str, ...] = ()
    expected: bool = False


@dataclass(frozen=True)
class Relation:
    kind: str
    source: str
    target: str
    location: Location
    multiplicity: str = ""  # how many a holding relation holds: "1", "*"; "" for the rest


@dataclass(frozen=True)
class Finding:
    code: str
    severity: str
    message: str
    location: Location
    subject: str = ""  # the entity it is about, by identity; "" for a file or a word, or not yet said (DS-426)


def _location(d: Mapping) -> Location:
    end = d.get("end", {})
    return Location(
        d.get("file", ""),
        int(d.get("line", 0)),
        int(d.get("column", 0)),
        int(end.get("line", 0)),
        int(end.get("column", 0)),
    )


def _finding(d: Mapping) -> Finding:
    return Finding(d["code"], d["severity"], d["message"], _location(d.get("location", {})), d.get("subject", ""))


@dataclass(frozen=True)
class Breach:
    """One binding that breaks a rule: its variables as bound and, for a never, the answer that breaks it."""

    bindings: tuple[tuple[str, str], ...]
    witness: tuple[tuple[str, str], ...]
    location: Location


@dataclass
class Model:
    """A workspace loaded: every entity by its identity, the relations, the findings, the metamodel,
    and what breaks each rule."""

    entities: dict[str, Entity]
    relations: list[Relation]
    findings: list[Finding]
    metamodel: dict
    breaches: dict[str, list[Breach]] = field(default_factory=dict)

    def find(self, identity: str) -> Entity | None:
        return self.entities.get(identity)

    def typed(self) -> TypedModel:
        """The model's entities as the classes generated from the driftspec domain (driftspec.typed.TypedModel), built
        once from the model's own entities and relations and kept; needs driftspec-kinds, the extra driftspec[typed]."""
        kept = self.__dict__.get("_typed")
        if kept is None:
            from . import typed as typing_

            kept = self.__dict__["_typed"] = typing_.typed(typing_.records(self), self.findings, self.relations)
        return kept

    def of_kind(self, kind: str) -> Iterator[Entity]:
        return (e for e in self.entities.values() if e.kind == kind)

    def named(self, name: str) -> list[Entity]:
        """The entities whose simple name is this one: what a reader means by a bare word."""
        return [e for e in self.entities.values() if e.name == name and not e.expected]

    def relations_of(self, identity: str) -> list[Relation]:
        return [r for r in self.relations if r.source == identity or r.target == identity]

    def in_file(self, path: str) -> list[Entity]:
        return [e for e in self.entities.values() if e.location.file == path]

    # what the metamodel says about a kind, read instead of listing kinds by hand (DS-122)
    def parents_of(self, kind: str) -> list[str]:
        """The kinds a kind may be written in, as the metamodel declares them."""
        return next((list(k.get("parents", [])) for k in self.metamodel.get("kinds", []) if k.get("kind") == kind), [])

    def category_of(self, kind: str) -> str:
        """What a kind is part of, as the metamodel says it (DS-427): structure, artefact, behaviour, logic or view."""
        return next((k.get("category", "") for k in self.metamodel.get("kinds", []) if k.get("kind") == kind), "")

    def in_a_box(self, kind: str) -> bool:
        """Whether a kind stands in a package or a module (a class, a function, an interface, a requirement),
        rather than inside another entity (a member, an outcome, an operation). A member kind, one a class holds and
        no package does, is a member even where a module may hold it too: a module's variable (DS-26)."""
        if kind in ("package", "module"):
            return True
        parents = set(self.parents_of(kind))
        member = "class" in parents and "package" not in parents
        return bool({"package", "module"} & parents) and not member

    def laid_out(self, kind: str) -> bool:
        """Whether a kind is laid out by a behaviour (a message, a frame) rather than declared: it stands
        only in a sequence or in a frame of one (DS-172)."""
        parents = set(self.parents_of(kind))
        return bool(parents) and parents <= {"sequence", "frame"}

    def named_kinds(self) -> set[str]:
        """The kinds a reference names: targets of a relation of the metamodel that stand in a box."""
        targets = {t for r in self.metamodel.get("relations", []) for t in r.get("to", [])}
        return {k for k in targets if self.in_a_box(k) and k not in ("package", "module")}

    def owner(self, entity: Entity) -> Entity:
        """The entity itself, or what it is drawn inside of when it does not stand in a box: a member's class,
        an outcome's use case, a rule's class through its method."""
        while entity.scope in self.entities and not self._stands_in_a_box(entity):
            entity = self.entities[entity.scope]
        return entity

    def _stands_in_a_box(self, entity: Entity) -> bool:
        """Whether this entity stands in a package or a module: its kind does, or it is written right in one, as a
        module's variable is (DS-26)."""
        return self.in_a_box(entity.kind) or self.entities[entity.scope].kind in ("package", "module")


@dataclass(frozen=True)
class Report:
    findings: list[Finding]
    counts: Mapping[str, int]
    coverage: list[Finding] = field(default_factory=list)  # kept apart from the findings: what is not yet written (DS-216)

    @property
    def errors(self) -> int:
        return int(self.counts.get("errors", 0))


def files(root: str | os.PathLike, nested: bool = True) -> list[str]:
    """The .ds files of the design's folder (e.g. design/), as the engine reads a workspace
    (Parser::parseDirectory): every regular file whose extension is .ds in every folder below it, dot-folders
    too; a link to a file is followed and a link to a folder is not; a broken link and a file named only ".ds"
    are no file of it; sorted. Only the folder's own files when nested is false."""
    found: list[str] = []
    for here, _, names in os.walk(os.fspath(root)):
        for name in names:
            path = os.path.join(here, name)
            if os.path.splitext(name)[1] == ".ds" and os.path.isfile(path):
                found.append(path)
        if not nested:
            break
    return sorted(found)


def read(source: Source) -> dict[str, str | bytes]:
    """The texts of a workspace: the .ds files of the design's folder (e.g. design/; files() says which) as their
    bytes, or a mapping given as it is, each text a str or bytes. The engine reads the bytes, so a file that is not
    UTF-8 is its finding, E-ENCODING, as it is on the command line, rather than a failure of Python's before the
    engine sees it (DS-411)."""
    if isinstance(source, Mapping):
        return {str(k): bytes(v) if isinstance(v, bytes | bytearray) else str(v) for k, v in source.items()}
    root = os.fspath(source)
    if not os.path.isdir(root):
        raise NotADirectoryError(root)
    texts: dict[str, str | bytes] = {}
    for path in files(root):
        with open(path, "rb") as fh:
            texts[path] = fh.read()
    return texts


def _several(source: object) -> bool:
    """Whether a source is a list of folders, each a spec (REQ-00909-1), rather than one folder or a mapping."""
    return isinstance(source, list | tuple)


def _read_all(folders: Sequence[str]) -> dict[str, str | bytes]:
    """The texts of every folder, as read() reads each."""
    texts: dict[str, str | bytes] = {}
    for folder in folders:
        texts.update(read(folder))
    return texts


def _entity(e: Mapping) -> Entity:
    return Entity(
        e["id"], e["kind"], e.get("name", ""), e.get("scope", ""), _location(e.get("location", {})),
        dict(e.get("fields", {})), tuple(e.get("flags", [])), bool(e.get("expected", False)),
    )


def _relation(r: Mapping) -> Relation:
    return Relation(r["kind"], r["from"], r["to"], _location(r.get("location", {})), r.get("multiplicity", ""))


def _model(data: Mapping) -> Model:
    entities = {e["id"]: _entity(e) for e in data["entities"]}
    relations = [_relation(r) for r in data["relations"]]
    breaches = {
        rule: [Breach(tuple(map(tuple, b["bindings"])), tuple(map(tuple, b["witness"])), _location(b.get("location", {}))) for b in list_]
        for rule, list_ in data.get("breaches", {}).items()
    }
    model = Model(entities, relations, [_finding(f) for f in data["findings"]], data.get("metamodel", {}), breaches)
    return model


def _report(data: Mapping) -> Report:
    counts = {k: int(data[k]) for k in ("entities", "expected", "relations", "errors")}
    counts["findings"] = len(data["findings"])
    return Report([_finding(f) for f in data["findings"]], counts, [_finding(f) for f in data.get("coverage", [])])


# ---- what the engine answers about a loaded workspace (DS-173) -----------------------------------


class NotImplemented(NotImplementedError):
    """A document asked in a technology the engine does not write it in (DS-398): the documents and the technologies
    need not make a complete matrix. It is a NotImplementedError, so a caller that catches that still does; one
    that cares reads which pair is missing."""

    def __init__(self, message: str, document: str, technology: str):
        super().__init__(message)
        self.document = document  # what was asked to be written: "diagram"; "" for any document
        self.technology = technology  # what it was asked to be written in


@dataclass(frozen=True)
class Answer:
    """One line of an answer of ds query: an entity named by identity, with what the question asked."""

    kind: str
    id: str
    detail: str
    source: str = ""  # a relation's two ends, as the model holds them; "" for every other answer (DS-445)
    target: str = ""


@dataclass(frozen=True)
class Step:
    """One message a scenario's path takes, and the behaviour (and scenario) its call goes on into."""

    message: str
    next: str
    next_path: str


@dataclass(frozen=True)
class Walked:
    """One message of a behaviour walked into what it calls, at the depth it was reached."""

    message: str
    depth: int


@dataclass(frozen=True)
class Frame:
    """A loop, an alt or an opt of a behaviour's tree: where it stands and what each side holds."""

    id: str
    kind: str
    frame: str
    at: int
    first: str
    else_: str
    two_sides: bool
    scenario: str
    else_scenario: str


@dataclass(frozen=True)
class Tree:
    """A behaviour's tree as written: its messages in order with the frame around each, its frames."""

    sequence: str
    messages: tuple[tuple[str, str], ...]
    frames: tuple[Frame, ...]


class Workspace:
    """A workspace loaded once and kept in the engine (DS-173): asked as often as needed, each answer
    a copy. Several may be loaded at once; each keeps its own model."""

    def __init__(self, source: Source | Sequence[str | os.PathLike], tests: str | os.PathLike | None = None):
        """A folder, a mapping of texts, or a list of folders read as as many specs, the first the reader's own
        (REQ-00909-1): each answer is the one ds gives for those folders, the others named with --with.

        ``tests`` names the JSON file with the tests that cite each verification, as ds render --tests takes it
        (REQ-01771-1): each verification shows them after the ones it lists. It is read again on every reload; a
        file that is no such document is a ValueError that says why, one that cannot be read an OSError."""
        self._tests = tests
        if _several(source):
            folders = [os.fspath(f) for f in source]
            self._native = _native.Workspace(_read_all(folders), folders)
        else:
            self._native = _native.Workspace(read(source))
        self._cite()

    def _cite(self) -> None:
        """The tests that cite each verification, read from their file and handed to the engine."""
        if self._tests is None:
            return
        with open(self._tests, encoding="utf-8") as fh:
            text = fh.read()
        try:
            self._native.cite(text)
        except RuntimeError as e:
            raise ValueError(f"cannot read the tests from {os.fspath(self._tests)}: {e}") from None

    def reload(self, source: Source | Sequence[str | os.PathLike], delta: bool = True) -> dict | None:
        """Loaded again from the source given, in place (DS-420): a file whose text has not changed is not parsed
        again. What it answered before stays as it was; what it answers after reads the new files. A list of folders
        is read again as the specs it was made with.

        With ``delta`` (the default) it returns what changed in the model since the model it held (REQ-01409-2,
        DS-1036), by identity key: ``{"entities": {"added", "changed", "moved", "removed"}, "findings": {"added",
        "changed", "removed"}, "relations": {"added", "removed"}}``. A changed entity names the fields that changed; a moved one
        changed only where it is written. Each finding carries its cause (facts, engine, both or unexplained) and the
        keys it binds that changed; a changed one, what it said before (REQ-01482-1). With ``delta=False`` it returns None and computes nothing, as a caller that
        reads only the report should ask."""
        files = _read_all([os.fspath(f) for f in source]) if _several(source) else read(source)
        self._cite()
        changed = self._native.reload(files, delta=delta)
        return None if changed is None else json.loads(changed)

    def model(self) -> Model:
        """The whole model, typed: what ds export says."""
        _outcome, built, _message = self._native.run("hand-model", {})  # built as Python objects, never as text (DS-459)
        return _model(built)

    def report(self) -> Report:
        """The check: what ds check --json says."""
        _outcome, built, _message = self._native.run("check-design", {})
        return _report(built)

    def find(self, identity: str) -> Entity | None:
        data = json.loads(self._native.find(identity))
        return _entity(data) if data else None

    def places(self, identity: str) -> tuple[FieldPlace, ...]:
        """Where each field of an entity is written, in the order written (REQ-01772-1): what a host that changes one
        field of a file asks. Empty when it writes none, or when nothing has that identity."""
        return tuple(
            FieldPlace(w["key"], _location(w["location"]), _location(w["value"]))
            for w in json.loads(self._native.places(identity))
        )

    def relations_from(self, identity: str) -> list[Relation]:
        return [_relation(r) for r in json.loads(self._native.relations_from(identity))]

    def relations_to(self, identity: str) -> list[Relation]:
        return [_relation(r) for r in json.loads(self._native.relations_to(identity))]

    def touching(self, identity: str) -> list[Relation]:
        return [_relation(r) for r in json.loads(self._native.touching(identity))]

    def members(self, scope: str) -> list[str]:
        return json.loads(self._native.members(scope))

    def parent(self, identity: str) -> str:
        return json.loads(self._native.parent(identity))

    def children(self, identity: str) -> list[str]:
        return json.loads(self._native.children(identity))

    def revision_of(self, artefact: str) -> str:
        return json.loads(self._native.revision_of(artefact))

    def tree(self, sequence: str) -> Tree:
        data = json.loads(self._native.tree(sequence))
        frames = tuple(
            Frame(f["id"], f["kind"], f["frame"], f["at"], f["first"], f["else"], f["two_sides"], f["scenario"], f["else_scenario"])
            for f in data["frames"]
        )
        return Tree(data["sequence"], tuple((m["id"], m["frame"]) for m in data["messages"]), frames)

    def steps(self, sequence: str, path: str = "") -> list[Step]:
        """The messages a scenario's path takes: "" the default path, "*" every branch."""
        return [Step(s["message"], s["next"], s["next_path"]) for s in json.loads(self._native.steps(sequence, path))]

    def walk(self, sequence: str, path: str = "", depth: int = 1) -> list[Walked]:
        return [Walked(w["message"], int(w["depth"])) for w in json.loads(self._native.walk(sequence, path, depth))]

    def ask(self, question: str, subject: str = "") -> list[Answer]:
        """A question of ds query, answered as ds query --json does."""
        _outcome, answers, _message = self._native.run("ask-model", {"question": question, "subject": subject})
        return [Answer(a["kind"], a["id"], a["detail"], a.get("from", ""), a.get("to", "")) for a in answers]

    def shows(self, diagram: str) -> list[Answer]:
        return self.ask("shows", diagram)

    def render(self, diagram: str, format: str = "text", width: int = 0) -> str:
        """A diagram drawn (svg, text, cells, ir, layout), wrapped to a width; "" when there is no such diagram.

        A format that is none of them raises NotImplemented, naming the document and the technology (DS-398)."""
        try:
            return self._native.render(diagram, format, width)
        except NotImplementedError as failure:  # the engine's NotImplemented: its message, document and technology
            raise NotImplemented(*failure.args) from None  # noqa: F901 (driftspec.NotImplemented, DS-398)

    def page(self, title: str, focus: list[str] | tuple[str, ...] = (), line: bool = False) -> str:
        """The viewer, framed on the identities given; with line, carrying the live session's Delta tab (DS-1153)."""
        return self._native.page(title, list(focus), line)



def load(source: Source) -> Model:
    """A workspace loaded for one look at the whole of it."""
    return Workspace(source).model()


def check(source: Source) -> Report:
    """The findings of a design, as `ds check --json` gives them: `.findings` is each one, `.errors` how many are errors."""
    return Workspace(source).report()


def render(source: Source, diagram: str, format: str = "text", width: int = 0) -> str:
    """A diagram drawn (svg, text, cells, ir, layout), wrapped to a width (0: none); "" when there is no such diagram.

    A format that is none of them raises NotImplemented, naming the document and the technology (DS-453)."""
    files = read(source)
    try:
        return _native.render(files, diagram, format, width)
    except NotImplementedError as failure:  # the engine's NotImplemented, as Workspace.render raises it (DS-398)
        raise NotImplemented(*failure.args) from None  # noqa: F901 (driftspec.NotImplemented, DS-398)


def page(source: Source, title: str, focus: list[str] | tuple[str, ...] = ()) -> str:
    """The viewer as one self-contained page, framed on the identities given."""
    return _native.page(read(source), title, list(focus))


# ---- how an identity is written, asked of the engine rather than copied (DS-173) -----------------

qualify = _native.qualify
outer = _native.outer
box_of = _native.box_of
package_of = _native.package_of
behaviour_of = _native.behaviour_of
subject_of = _native.subject_of
scenario_of = _native.scenario_of
without_revision = _native.without_revision


def line(workspace: str | os.PathLike) -> list[str]:
    """The workspace's line for the live session's Delta tab (DS-1153, REQ-01610-1), as `ds history <workspace> -f line`
    writes it: JSON lines, the index first and then one record per step. Read by the ds command the package installs
    beside itself, else the one on the PATH; RuntimeError, with what ds said, when it reads none (a folder outside
    git: no-history)."""
    import shutil
    import subprocess
    import sysconfig

    here = os.path.join(sysconfig.get_path("scripts"), "ds.exe" if os.name == "nt" else "ds")
    command = here if os.path.isfile(here) else shutil.which("ds")
    if not command:
        raise RuntimeError("no ds command beside the package or on the PATH")
    ran = subprocess.run([command, "history", os.fspath(workspace), "-f", "line"], capture_output=True, text=True,
                         encoding="utf-8")
    if ran.returncode != 0:
        raise RuntimeError(ran.stderr.strip() or f"ds history exited {ran.returncode}")
    return ran.stdout.splitlines()


def severities() -> list[dict]:
    """The severity table of the language, as the engine writes it (DS-386): each severity's name, whether a finding
    of it fails (fails), whether it is kept apart as coverage (keptApart), and what an editor shows it as (editor:
    error, warning, information or hint), in the engine's order. A door reads a severity here, never by its name."""
    return json.loads(_native.severities())


def session() -> dict:
    """What the live session says of ds (driftcore's engine.py): how the page and the agent's server are called, what
    starts one, the folder a workspace keeps its notes in, the words and the identities a .ds is coloured by, and
    ds's name and what of a design has an identity, as an agent reads them (DS-1397)."""
    return {
        "name": "driftspec live",
        "command": "driftspec-live",
        "folder": ".driftspec",
        "words": ("package module class interface enum struct requirement verification constraint usecase rule definition sequence "
                  "diagram walkthrough deployment node for where never holds if in status title text rationale tags method tests "
                  "kind language abstract static").split(),
        "ids": r"(?:REQ|SREQ|VER|CST|UC)-\d{5}-\d+",
        "tool": "DriftSpec",
        "things": ["box", "class", "member", "interface", "requirement", "sequence"],
    }


def expected_at(text: str, line: int, column: int) -> list[str]:
    """What the grammar takes at a place of a text (0-based line and column)."""
    return json.loads(_native.expected_at(text, line, column))
