"""driftspec-lsp: a language server for .ds files, on the Python face (DS-85).

    driftspec-lsp                  # speaks LSP on stdin/stdout: an editor starts it
    driftspec-lsp --version        # prints the version and ends
    driftspec-lsp --help           # prints this text and ends

The workspace is every .ds file under the root the editor opens, with the buffers it holds on
top: unsaved text is what is checked. On every change the workspace is loaded again in place and
each file gets its diagnostics, once the typing pauses (DS-628); each diagnostic spans what the finding
is about, not one character. A word under the cursor leads to the entities so named; hover says
what one is; completion offers what the grammar takes at the cursor and the names the model declares.

The server is a door (DS-422): a DesignServer owns the protocol and one Editor per design, and every
feature is a method. Nothing is kept at the module's level but what never changes.
"""

from __future__ import annotations

import asyncio
import json
import nturl2path
import os
import re
import sys
from urllib.parse import unquote, urlparse

from drift_core.live.browser import open_in_browser
from lsprotocol import types as lsp
from pygls.exceptions import JsonRpcInvalidParams
from pygls.lsp.server import LanguageServer

import driftspec

WORD = re.compile(r"[A-Za-z_][\w-]*(?:(?:::|@)[A-Za-z_][\w-]*)*")

# What a diagnostic spans when the engine gives no end on the finding's line: the name at its column, or the one
# character there (a brace, an arrow), in the bytes the engine counts columns in.
SPAN = re.compile(rb"[\w@:.-]+|\S")

# The two places completion knows what fits (DS-847): after an annotation's word, and after a message's arrow.
ANNOTATED = re.compile(r"@([a-z]+)\s+[\w-]*$")
SENT = re.compile(r"^\s*(?:[\w.]+\s+)?->\s*\w*$")
OPENS = re.compile(r"^\s*sequence\s+([\w@:.-]+)")
LOCAL = re.compile(r"^\s*local\s+(\w+)\s*:")
# the frames a sequence holds: a block of one of them is still inside the sequence
FRAME = re.compile(r"^\s*(?:\}\s*)?(?:opt|alt|else|loop|attempt|group|on)\b")
# The relation each annotation makes: what it may name is what the metamodel says that relation goes to.
ANNOTATIONS = {
    "requirement": "satisfies",
    "refines": "refines",
    "constraint": "constrained-by",
    "interface": "realises",
    "consumes": "consumes",
    "verification": "exercised-by",
}

# How long an edit waits for the next before the design is checked again (DS-628): typing checks once per pause.
DEBOUNCE = 0.15

# What an editor shows a finding as, read from the severity table (DS-386): each severity by its editor mapping, so
# no severity is named here; the words on the right are the protocol's own.
EDITOR = {
    "error": lsp.DiagnosticSeverity.Error,
    "warning": lsp.DiagnosticSeverity.Warning,
    "information": lsp.DiagnosticSeverity.Information,
    "hint": lsp.DiagnosticSeverity.Hint,
}
SEVERITY = {s["name"]: EDITOR[s["editor"]] for s in driftspec.severities()}


class Kinds:
    """The editor's own words for the kinds (DS-422): the symbol each is listed as and the fields hover says. What a
    kind is part of is the metamodel's (DS-427, Model.category_of), and a test holds every kind named to the metamodel."""

    SYMBOL = {
        "package": lsp.SymbolKind.Package,
        "module": lsp.SymbolKind.Module,
        "class": lsp.SymbolKind.Class,
        "function": lsp.SymbolKind.Function,
        "method": lsp.SymbolKind.Method,
        "interface": lsp.SymbolKind.Interface,
        "requirement": lsp.SymbolKind.Key,
        "usecase": lsp.SymbolKind.Event,
    }
    HOVER = (
        "title",
        "params",
        "returns",
        "type",
        "status",
    )  # the fields hover says, in this order

    @classmethod
    def named(cls) -> set[str]:
        """Every kind the door names."""
        return set(cls.SYMBOL)


def on_windows_drive(path: str) -> bool:
    """Whether a path starts with a Windows drive, C:/ or C:\\, which a URI parser takes for a scheme (DS-844)."""
    return re.match(r"[A-Za-z]:[\\/]", path) is not None


def on_disk(uri: str) -> bool:
    """Whether a document is a file: a new buffer an editor has not saved (untitled:Untitled-1) is not."""
    return urlparse(uri).scheme in ("", "file") or on_windows_drive(uri)


def path_of(uri: str) -> str:
    """The file a document is; one that is no file is named by its URI, which no path starts as."""
    if not on_disk(uri):
        return uri
    if on_windows_drive(uri):
        return os.path.realpath(uri) if os.name == "nt" else uri
    path = urlparse(uri).path
    if on_windows_drive(
        path[1:]
    ):  # file:///C:/work/a.ds: the drive follows the path's first /, by Windows' rule
        windows = nturl2path.url2pathname(path)
        return os.path.realpath(windows) if os.name == "nt" else windows
    return os.path.realpath(unquote(path))


def uri_of(path: str) -> str:
    if on_windows_drive(path):
        return "file:" + nturl2path.pathname2url(
            path
        )  # file:///C:/work/a.ds, by Windows' rule
    return "file://" + os.path.abspath(path) if on_disk(path) else path


def holds_ds(directory: str) -> bool:
    """Whether a folder holds .ds files of its own, by the rule the engine reads them with (driftspec.files)."""
    return bool(driftspec.files(directory, nested=False))


def location_of(e: driftspec.Entity) -> lsp.Location:
    p = lsp.Position(max(e.location.line - 1, 0), max(e.location.column - 1, 0))
    return lsp.Location(uri=uri_of(e.location.file), range=lsp.Range(p, p))


def range_of(location: driftspec.Location, source: str | bytes) -> lsp.Range:
    """Where a diagnostic is drawn: the finding's own span when the engine gives one that ends on its line, else what
    starts at its column (SPAN); never a lone character in front of a name. The engine counts columns in bytes, the
    range in characters."""
    lines = (source.encode() if isinstance(source, str) else source or b"").splitlines()
    line = max(location.line - 1, 0)
    raw = lines[line] if line < len(lines) else b""
    start = max(location.column - 1, 0)
    if location.end_line == location.line and location.end_column > location.column:
        end = location.end_column - 1
    else:
        m = SPAN.match(raw, start)
        end = m.end() if m else start + 1

    def chars(at: int) -> int:
        return len(raw[:at].decode("utf-8", "replace")) + max(at - len(raw), 0)

    return lsp.Range(
        lsp.Position(line, chars(start)),
        lsp.Position(line, max(chars(end), chars(start) + 1)),
    )


def is_index(value) -> bool:
    """Whether a command's argument is a line or a character: a whole number from 0, as a number or as text."""
    return not isinstance(value, bool) and str(value).isdecimal()


def optional(rest: tuple) -> tuple[int, str]:
    """The width to draw at and the word the editor sees under the cursor, from what pygls passes on."""
    width = (
        int(rest[0]) if len(rest) > 0 and rest[0] else 0
    )  # DesignServer.command has checked it is a number
    typed = str(rest[1]) if len(rest) > 1 and rest[1] else ""
    return width, typed


class Editor:
    """One design as an editor works on it: its folder, the workspace kept loaded and reloaded in place (DS-420), the
    model read from it once per version and only when a request asks, and the files that carry diagnostics."""

    def __init__(self, root: str):
        self.root: str = root
        self.workspace: driftspec.Workspace | None = None
        self.model: driftspec.Model | None = (
            None  # the version's model, read when a request asks
        )
        self.published: set[str] = set()  # the files that carry diagnostics

    def files(self, ls: LanguageServer) -> dict[str, str | bytes]:
        """The design's files, the buffers on top: unsaved text is what is checked. A buffer that is no file is a design
        of its own (DS-828)."""
        if not on_disk(self.root):
            doc = ls.workspace.text_documents.get(self.root)
            return {self.root: doc.source} if doc else {}
        files = {
            os.path.realpath(p): text for p, text in driftspec.read(self.root).items()
        }
        for (
            uri,
            doc,
        ) in (
            ls.workspace.text_documents.items()
        ):  # the buffers, saved or not, win over the disk
            path = path_of(uri)
            if path.endswith(".ds") and path.startswith(self.root + os.sep):
                files[path] = doc.source
        return files

    def refresh(self, ls: LanguageServer) -> None:
        """The workspace loaded again with the buffers on top, in place, and each file's diagnostics from its check:
        the model the requests read is read again only when one asks."""
        files = self.files(ls)
        if self.workspace is not None:
            self.workspace.reload(
                files, delta=False
            )  # the editor reads the report, not the delta (REQ-01409-2)
        else:
            self.workspace = driftspec.Workspace(
                files
            )  # kept: the findings, the drawings and the viewer ask it
        self.model = None
        by_file: dict[str, list[lsp.Diagnostic]] = {path: [] for path in files}
        for f in self.workspace.report().findings:
            by_file.setdefault(f.location.file, []).append(
                lsp.Diagnostic(
                    range=range_of(f.location, files.get(f.location.file, "")),
                    message=f.message,
                    severity=SEVERITY[f.severity],
                    code=f.code,
                    source="ds",
                    # the entity it is about, by identity (DS-488): kept by the editor and handed back with the diagnostic
                    data={"subject": f.subject} if f.subject else None,
                )
            )
        for path in (
            set(by_file) | self.published
        ):  # a file that is clean now is cleared
            ls.text_document_publish_diagnostics(
                lsp.PublishDiagnosticsParams(
                    uri=uri_of(path), diagnostics=by_file.get(path, [])
                )
            )
        self.published = {p for p, d in by_file.items() if d}

    def typed(self) -> driftspec.Model:
        """The version's model, read from the engine the first time a request asks for it."""
        if self.model is None:
            self.model = self.workspace.model()
        return self.model

    def entities_for(self, word: str) -> list[driftspec.Entity]:
        """The entities a word names: the one with that identity, or those whose name it ends with."""
        model = self.typed()
        if not word:
            return []
        exact = model.find(word)
        if exact:
            return [exact]
        tail = word.split("::")[-1].split("@")[-1]
        return [e for e in model.named(tail) if e.id.endswith(word) or e.name == word]

    def enclosing(self, path: str, line: int) -> driftspec.Entity | None:
        """The declaration a line of a file is written in: the nearest one that opens above it, whatever its kind
        (DS-427), an operator, an outcome, a rule, a definition and a state as a class is. A message or a frame is
        laid out by its behaviour, not declared: it is read as the sequence it is written in."""
        model = self.typed()
        candidates = [e for e in model.in_file(path) if e.location.line - 1 <= line]
        if not candidates:
            return None
        best = max(candidates, key=lambda e: (e.location.line, e.location.column))
        while (
            model.laid_out(best.kind) and best.scope in model.entities
        ):  # a message, a frame: its sequence
            best = model.entities[best.scope]
        if best.kind == "sequence":  # a sequence draws through its subject
            subject = model.find(best.fields.get("subject", "")) or model.find(
                best.scope
            )
            return subject or best
        return best

    def annotated_by(self, word: str) -> list[driftspec.Entity]:
        """What an annotation may name: the entities of the kinds its relation goes to."""
        model = self.typed()
        kinds = {
            k
            for r in model.metamodel.get("relations", [])
            if r["kind"] == ANNOTATIONS.get(word)
            for k in r["to"]
        }
        return [
            e for e in model.entities.values() if e.kind in kinds and not e.expected
        ]

    def receivers(self, lines: list[str], line: int) -> list[tuple[str, str]]:
        """Who a message of the sequence a line is in can go to, each with what it is: its locals, the parameters of
        its subject, the attributes and the methods of its subject's class, and the functions beside it."""
        out: list[tuple[str, str]] = []
        subject = None
        depth = (
            0  # blocks closed below, walking up: what they hold is not around the line
        )
        for text in reversed(lines[:line]):
            if m := LOCAL.match(text):
                out.append((m.group(1), "local"))
            depth += text.count("}") - text.count("{")
            if depth >= 0:
                continue
            # the first block around the line: a sequence answers, one of its frames is passed, anything else ends it
            if m := OPENS.match(text):
                subject = next(iter(self.entities_for(m.group(1))), None)
                break
            if not FRAME.match(text):
                return []
            depth = 0
        if subject is None:
            return []
        out += [
            (name, "parameter")
            for name in re.findall(
                r"(\w+)\s*:(?!:)", str(subject.fields.get("params", ""))
            )
        ]
        model = self.typed()
        holder = (
            subject if subject.kind == "class" else model.entities.get(subject.scope)
        )
        if holder is not None:
            out += [
                (e.name, e.kind)
                for e in model.entities.values()
                if e.scope == holder.id
                and e.kind in ("attribute", "method", "function")
            ]
        return list(dict.fromkeys(out))

    def subject_of(self, word: str) -> tuple[str, str]:
        """('diagram', name) when the word names a diagram, ('entity', id) when it names an entity, or ('', '')."""
        model = self.typed()
        if (
            model.find("diagram:" + word)
            or model.find(word)
            and model.find(word).kind == "diagram"
        ):
            return "diagram", word.removeprefix("diagram:")
        found = self.entities_for(word)
        return ("entity", found[0].id) if found else ("", "")

    def with_focus(
        self, files: dict[str, str | bytes], identity: str
    ) -> tuple[dict[str, str | bytes], str]:
        """The workspace with a diagram of one entity and what it relates to, written on the fly; a member is drawn
        as the class it belongs to."""
        model = self.typed()
        entity = model.find(identity)
        if (
            entity
        ):  # a member, an outcome, a rule in a member: drawn as what holds it (DS-122)
            entity = model.owner(entity)
            identity = entity.id
        if (
            entity and model.category_of(entity.kind) == "logic"
        ):  # a state: drawn as its subject; a rule, in its box
            subject = next(
                (
                    r.target
                    for r in model.relations_of(entity.id)
                    if r.source == entity.id and r.kind == "behaviour-of"
                ),
                "",
            )
            held = model.find(subject) or model.entities.get(entity.scope)
            if held:
                entity = model.owner(held)
                identity = entity.id
        kind = (
            "requirement"
            if entity and model.category_of(entity.kind) == "artefact"
            else "class"
        )
        name = "__Focus"
        files = dict(files)
        files["__focus__.ds"] = (
            f"diagram {name} {{\n  kind: {kind}\n  include: {identity}\n  neighbours: 1\n}}\n"
        )
        return files, name


class DesignServer:
    """The language server: the protocol, and one Editor per design a document belongs to. Every feature is a method;
    each finds the Editor of its document and answers from it."""

    def __init__(self):
        self.ls = LanguageServer("driftspec-lsp", driftspec.__version__)
        self.editors: dict[str, Editor] = {}  # every design open, by its folder
        self.pending: dict[
            str, asyncio.TimerHandle
        ] = {}  # the check an edit waits on, by design (DS-628)
        for feature in (lsp.TEXT_DOCUMENT_DID_OPEN, lsp.TEXT_DOCUMENT_DID_SAVE):
            self.ls.feature(feature)(self.handler(self.changed))
        self.ls.feature(lsp.TEXT_DOCUMENT_DID_CLOSE)(self.handler(self.closed))
        self.ls.feature(lsp.TEXT_DOCUMENT_DID_CHANGE)(self.handler(self.edited))
        self.ls.feature(lsp.TEXT_DOCUMENT_DEFINITION)(self.handler(self.definition))
        self.ls.feature(lsp.TEXT_DOCUMENT_REFERENCES)(self.handler(self.references))
        self.ls.feature(lsp.TEXT_DOCUMENT_HOVER)(self.handler(self.hover))
        self.ls.feature(lsp.TEXT_DOCUMENT_COMPLETION)(self.handler(self.completion))
        self.ls.feature(lsp.TEXT_DOCUMENT_DOCUMENT_SYMBOL)(self.handler(self.symbols))
        self.ls.command("driftspec.draw")(self.command("driftspec.draw", self.draw))
        self.ls.command("driftspec.view")(self.command("driftspec.view", self.view))

    @staticmethod
    def handler(feature):
        """A feature as pygls registers it: a function of its own (pygls marks what it registers), taking the server
        and the request's parameters."""

        def handle(ls: LanguageServer, params):
            return feature(ls, params)

        return handle

    @staticmethod
    def command(name: str, feature):
        """A command as pygls registers it: a function of its own, taking the server and the command's arguments. One
        sent without its place is told what it takes (DS-821)."""

        def run(ls: LanguageServer, *args):
            if (
                len(args) < 3
                or not isinstance(args[0], str)
                or not all(is_index(a) for a in args[1:3])
            ):
                raise JsonRpcInvalidParams(
                    f"{name} takes [uri, line, character], then a width and a word if you like; "
                    "line and character are whole numbers counted from 0"
                )
            if len(args) > 3 and args[3] and not is_index(args[3]):
                raise JsonRpcInvalidParams(
                    f"{name}: the width is a whole number, or 0 for none"
                )
            return feature(ls, *args)

        return run

    def workspace_of(self, ls: LanguageServer, path: str) -> str:
        """The design a file belongs to: from its folder up while the folder above holds .ds files of its own, never
        past the project root. design/ds/scene.ds is design/; examples/hola/core/x.ds is examples/hola/, apart from
        every other example. A buffer that is no file belongs to no folder: it is a design of its own (DS-828)."""
        if not on_disk(path):
            return path
        top = os.path.realpath(ls.workspace.root_path or "/")
        here = os.path.dirname(path)
        while True:
            up = os.path.dirname(here)
            if up == here or not up.startswith(top) or not holds_ds(up):
                return here
            here = up

    def editor_of(self, ls: LanguageServer, uri: str) -> Editor:
        """The Editor of the design a document belongs to, loaded if it is not yet; a check an edit waits on runs first,
        so a request reads what was typed (DS-628)."""
        ws = self.workspace_of(ls, path_of(uri))
        if ws not in self.editors:
            self.editors[ws] = Editor(ws)
            self.editors[ws].refresh(ls)
        elif ws in self.pending:
            self.pending.pop(ws).cancel()
            self.editors[ws].refresh(ls)
        return self.editors[ws]

    def word_at(self, ls: LanguageServer, uri: str, position: lsp.Position) -> str:
        lines = ls.workspace.get_text_document(uri).lines
        line = lines[position.line] if position.line < len(lines) else ""
        for m in WORD.finditer(line):
            if m.start() <= position.character <= m.end():
                return m.group(0)
        return ""

    def subject_at(
        self,
        ls: LanguageServer,
        editor: Editor,
        uri: str,
        line: int,
        character: int,
        typed: str = "",
    ) -> tuple[str, str]:
        """('diagram', name) for a diagram under the cursor, ('entity', id) for an entity, or ('', word). The editor may
        send the word it sees under the cursor too: it is tried when the position finds nothing (a column counted in
        bytes against one counted in characters, past an accent or an arrow)."""
        for word in (
            self.word_at(ls, uri, lsp.Position(line, character)),
            WORD.search(typed or "") and WORD.search(typed).group(0) or "",
        ):
            what, name = editor.subject_of(word)
            if what:
                return what, name
        inside = editor.enclosing(
            path_of(uri), line
        )  # no name under the cursor: what it is written in
        if inside:
            return (
                ("diagram", inside.name)
                if inside.kind == "diagram"
                else ("entity", inside.id)
            )
        return "", self.word_at(ls, uri, lsp.Position(line, character)) or typed

    # ---- the features
    def edited(self, ls: LanguageServer, params) -> None:
        """An edit: the design checked once the typing pauses for DEBOUNCE, each edit putting off the check the one
        before it asked; with no event loop running (a caller of its own), at once."""
        ws = self.workspace_of(ls, path_of(params.text_document.uri))
        try:
            loop = asyncio.get_running_loop()
        except RuntimeError:
            return self.changed(ls, params)
        if ws in self.pending:
            self.pending.pop(ws).cancel()
        self.pending[ws] = loop.call_later(DEBOUNCE, self.changed, ls, params)

    def changed(self, ls: LanguageServer, params) -> None:
        ws = self.workspace_of(ls, path_of(params.text_document.uri))
        if ws in self.pending:  # checked now: what an edit waited on is done too
            self.pending.pop(ws).cancel()
        if ws not in self.editors:
            self.editors[ws] = Editor(ws)
        self.editors[ws].refresh(ls)

    def closed(self, ls: LanguageServer, params) -> None:
        """A buffer that is no file is gone once closed: its diagnostics are cleared and its design forgotten."""
        ws = params.text_document.uri
        if on_disk(ws):
            return
        if ws in self.pending:
            self.pending.pop(ws).cancel()
        if self.editors.pop(ws, None) is not None:
            ls.text_document_publish_diagnostics(
                lsp.PublishDiagnosticsParams(uri=ws, diagnostics=[])
            )

    def definition(
        self, ls: LanguageServer, params: lsp.DefinitionParams
    ) -> list[lsp.Location]:
        editor = self.editor_of(ls, params.text_document.uri)
        return [
            location_of(e)
            for e in editor.entities_for(
                self.word_at(ls, params.text_document.uri, params.position)
            )
        ]

    def references(
        self, ls: LanguageServer, params: lsp.ReferenceParams
    ) -> list[lsp.Location]:
        editor = self.editor_of(ls, params.text_document.uri)
        model = editor.typed()
        out = []
        for e in editor.entities_for(
            self.word_at(ls, params.text_document.uri, params.position)
        ):
            for r in model.relations_of(e.id):
                if r.target == e.id and r.kind != "contains" and r.location.file:
                    p = lsp.Position(
                        max(r.location.line - 1, 0), max(r.location.column - 1, 0)
                    )
                    out.append(
                        lsp.Location(uri=uri_of(r.location.file), range=lsp.Range(p, p))
                    )
        return out

    def hover(self, ls: LanguageServer, params: lsp.HoverParams) -> lsp.Hover | None:
        editor = self.editor_of(ls, params.text_document.uri)
        found = editor.entities_for(
            self.word_at(ls, params.text_document.uri, params.position)
        )
        if not found:
            return None
        parts = []
        report = editor.workspace.report() if editor.workspace is not None else None
        for e in found[:3]:
            lines = [f"**{e.kind}** `{e.id}`"]
            for key in Kinds.HOVER:
                if e.fields.get(key):
                    lines.append(f"{key}: {e.fields[key]}")
            # its own problems, wherever they are written: the findings whose subject it is (DS-488)
            own = [
                f
                for f in (report.findings + report.coverage if report else [])
                if f.subject == e.id
            ]
            for f in own[:5]:
                lines.append(f"`{f.code}` {f.message}")
            if len(own) > 5:
                lines.append(f"and {len(own) - 5} more")
            parts.append("  \n".join(lines))
        return lsp.Hover(
            contents=lsp.MarkupContent(
                kind=lsp.MarkupKind.Markdown, value="\n\n---\n\n".join(parts)
            )
        )

    def completion(
        self, ls: LanguageServer, params: lsp.CompletionParams
    ) -> lsp.CompletionList:
        editor = self.editor_of(ls, params.text_document.uri)
        doc = ls.workspace.get_text_document(params.text_document.uri)
        line = (
            doc.lines[params.position.line]
            if params.position.line < len(doc.lines)
            else ""
        )
        before = line[: params.position.character]
        if (m := ANNOTATED.search(before)) and m.group(1) in ANNOTATIONS:
            return lsp.CompletionList(
                is_incomplete=False,
                items=[
                    lsp.CompletionItem(
                        label=e.name, kind=lsp.CompletionItemKind.Class, detail=e.kind
                    )
                    for e in editor.annotated_by(m.group(1))
                ],
            )
        if SENT.match(before) and (
            found := editor.receivers(doc.lines, params.position.line)
        ):
            return lsp.CompletionList(
                is_incomplete=False,
                items=[
                    lsp.CompletionItem(
                        label=name, kind=lsp.CompletionItemKind.Variable, detail=what
                    )
                    for name, what in found
                ],
            )
        items = [
            lsp.CompletionItem(label=w, kind=lsp.CompletionItemKind.Keyword)
            for w in driftspec.expected_at(
                doc.source, params.position.line, params.position.character
            )
            if w not in ("key: value",)
        ]
        model = editor.typed()  # the names the model declares that a reference can name, as the metamodel says (DS-122)
        seen = set()
        named = model.named_kinds()
        for e in model.entities.values():
            if e.kind in named and not e.expected and e.name not in seen:
                seen.add(e.name)
                items.append(
                    lsp.CompletionItem(
                        label=e.name, kind=lsp.CompletionItemKind.Class, detail=e.kind
                    )
                )
        return lsp.CompletionList(is_incomplete=False, items=items)

    def symbols(
        self, ls: LanguageServer, params: lsp.DocumentSymbolParams
    ) -> list[lsp.SymbolInformation]:
        model = self.editor_of(ls, params.text_document.uri).typed()
        path = path_of(params.text_document.uri)
        # every declaration of the file; what a behaviour lays out (messages, frames) is no declaration (DS-122)
        return [
            lsp.SymbolInformation(
                name=e.name,
                kind=Kinds.SYMBOL.get(e.kind, lsp.SymbolKind.Object),
                location=location_of(e),
            )
            for e in model.in_file(path)
            if not e.expected and not model.laid_out(e.kind)
        ]

    def draw(
        self, ls: LanguageServer, uri: str, line: int, character: int, *rest
    ) -> dict:
        """rest: the width to draw at and the word the editor sees under the cursor, both optional (pygls counts
        arguments strictly, so the optional ones come through *rest)."""
        width, typed = optional(rest)
        line, character = int(line), int(character)
        editor = self.editor_of(ls, uri)
        what, name = self.subject_at(ls, editor, uri, line, character, typed)
        if not what:
            return {
                "title": "",
                "text": f"nothing in {editor.root} is named '{name}': put the cursor on a diagram or an entity",
            }
        if (
            what == "entity"
        ):  # a diagram written for the entity: a workspace of its own for this drawing
            files, diagram = editor.with_focus(editor.files(ls), name)
            text = driftspec.render(files, diagram, "text", width)
        else:
            text = editor.workspace.render(name, "text", width)
        return {"title": name, "text": text or f"{name} draws nothing"}

    def view(
        self, ls: LanguageServer, uri: str, line: int, character: int, *rest
    ) -> dict:
        _, typed = optional(rest)
        line, character = int(line), int(character)
        editor = self.editor_of(ls, uri)
        what, name = self.subject_at(ls, editor, uri, line, character, typed)
        if (
            what == "diagram"
        ):  # framed on what the diagram shows, as ds render <ws> <diagram> does
            ir = editor.workspace.render(name, "ir", 0)
            focus = [n["id"] for n in json.loads(ir).get("nodes", [])] if ir else []
        else:
            focus = [name] if name else []
        html = editor.workspace.page(os.path.basename(editor.root), focus)
        out = os.path.join(os.path.expanduser("~/.cache/driftspec"), "view.html")
        os.makedirs(os.path.dirname(out), exist_ok=True)
        with open(out, "w", encoding="utf-8") as fh:
            fh.write(html)
        open_in_browser(out)
        return {"path": out, "focus": focus}


def main(argv: list[str] | None = None) -> None:
    args = sys.argv[1:] if argv is None else argv
    if "--help" in args or "-h" in args:
        print(__doc__)
    elif "--version" in args:
        print(f"driftspec-lsp {driftspec.__version__}")
    else:  # an editor may pass --stdio, which is what it does
        DesignServer().ls.start_io()


if __name__ == "__main__":
    main()
