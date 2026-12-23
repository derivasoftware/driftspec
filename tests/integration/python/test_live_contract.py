"""driftspec.live, its contract declared once (REQ-00090-1, REQ-00091-3, REQ-00089-2): the HTTP routes, the MCP
tools and the command line are read from one table, agree with it, and publish what version 4 did."""

import json
import os
import sys
import urllib.request

import pytest

sys.path.insert(
    0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
)
import drift_core.live.live_http as live_http  # noqa: E402
import drift_core.live.live_mcp as live_mcp  # noqa: E402
import driftspec.live as live  # noqa: E402
from drift_core.live.live_contract import CONTRACT, LIVE  # noqa: E402
from live_helpers import ANSWER, workspace  # noqa: E402

__verifies__ = ("VER-00250-3",)

# what GET /contract publishes (version 7: a diagram by name and the source, read only, DS-1162; 6: the Delta tab's line, DS-1153; 5: the coverage, DS-386) and what tools/list said before the contract was a
# table (DS-322): a client reads these bytes; driftcore words them for any tool: live_open and live_focus name no kind of a design (DS-1393)
PUBLISHED = '{"version": 7, "state": ["contract", "workspace", "title", "version", "boot", "findings", "coverage", "counts", "history", "selection", "error", "notes", "highlights", "rules", "comments", "isolated"], "routes": {"GET /": "the page: the viewer that follows the session", "GET /page": "the viewer of the current model, one self-contained page", "GET /state": "the state: contract, workspace, title, version, boot, findings, coverage, counts, history, selection, error, notes, highlights, rules, comments, isolated", "GET /events": "server-sent events: model (the state, on every change), focus, annotate, isolate, error", "GET /selection": "what the reader has selected", "GET /contract": "this contract", "GET /delta/index": "the workspace\'s line for the Delta tab (DS-1153): its index, read once in the background; until then {state, why}, and {offered: false} from a tool that reads none", "GET /delta/step/<k>": "the k-th step of the line: what it changed, its fields and its drawings", "GET /drawing?name=<diagram>": "one diagram of the workspace drawn as the tool draws it, in svg (DS-1162)", "GET /source/files": "the workspace\'s files, relative to it (DS-1162)", "GET /source?file=<file>": "a file of the workspace, with the entities written in it and their lines (DS-1162)", "GET /place?id=<identity>": "where an entity is written: its file and lines (DS-1162)", "POST /selection": "{id, label}: the reader selected an identity", "POST /focus": "{id, also}: take the reader to an identity", "POST /note": "{id, text, tone}: a bubble on an identity; empty text removes it", "POST /highlight": "{ids, tone, add}: light identities; replaces the highlight unless add", "POST /clear": "{what}: notes, highlights or all", "POST /seen": "{ids, seen}: the reader marks notes seen (or not)", "POST /comment": "{id, text}: the reader writes a comment on an identity for the agent", "POST /unread": "{mark}: the comments the agent has not read; marked read unless mark is false", "POST /isolate": "{ids, tell}: show only these boxes; empty shows everything"}, "tones": ["accent", "info", "ok", "warn", "bad", "req", "you", "set-1", "set-2", "set-3", "set-4", "set-5", "set-6"]}'
TOOLS_V4 = '[{"name": "live_open", "description": "Open a workspace in the live viewer (starts the server if needed) and open the browser.", "inputSchema": {"type": "object", "properties": {"workspace": {"type": "string"}}, "required": ["workspace"]}}, {"name": "live_focus", "description": "Take the reader to an identity (a box, a member or whatever else its model names) in the live viewer: it is selected and framed.", "inputSchema": {"type": "object", "properties": {"id": {"type": "string"}, "also": {"type": "array", "items": {"type": "string"}}}, "required": ["id"]}}, {"name": "live_note", "description": "Put a speech bubble on an identity in the live viewer; the same identity replaces its bubble, empty text removes it. tone: accent, info, ok, bad, req.", "inputSchema": {"type": "object", "properties": {"id": {"type": "string"}, "text": {"type": "string"}, "tone": {"type": "string"}}, "required": ["id", "text"]}}, {"name": "live_highlight", "description": "Highlight identities of any perspective in the live viewer with a tone; replaces the previous highlight unless add is true.", "inputSchema": {"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}, "tone": {"type": "string"}, "add": {"type": "boolean"}}, "required": ["ids"]}}, {"name": "live_clear", "description": "Clear the notes, the highlights or both (what: notes, highlights, all) in the live viewer.", "inputSchema": {"type": "object", "properties": {"what": {"type": "string"}}}}, {"name": "live_comments", "description": "What the reader wrote for the agent in the live viewer since the last call: each comment with the identity it is on; they are marked read unless peek is true. Answer with live_note on the same identity.", "inputSchema": {"type": "object", "properties": {"peek": {"type": "boolean"}}}}, {"name": "live_isolate", "description": "Show only these boxes in the live viewer, with what they use from outside as ghosts; an empty list shows everything.", "inputSchema": {"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}}, "required": ["ids"]}}, {"name": "live_selection", "description": "What the reader has selected in the live viewer.", "inputSchema": {"type": "object", "properties": {}}}, {"name": "live_state", "description": "The live session: its version and the findings.", "inputSchema": {"type": "object", "properties": {}}}]'

# what the server writes itself rather than answering as JSON
SERVED = {
    "/",
    "/page",
    "/events",
    "/delta/index",
    "/delta/step/<k>",  # the line's, as the tool wrote it (DS-1153)
    "/drawing?name=<diagram>",
    "/source/files",
    "/source?file=<file>",
    "/place?id=<identity>",
}  # read only (DS-1162)
DOOR_TOOLS = {"live_open"}  # the MCP door's own: it starts a session
DOOR_COMMANDS = {"serve", "mcp"}  # the command line's own


@pytest.fixture
def session(tmp_path):
    served = live.serve(workspace(str(tmp_path)), 0, block=False)
    yield served
    served.stop()


class TestContract:
    def test_the_contract_publishes_its_version_byte_for_byte(self):
        assert (
            json.dumps(CONTRACT) == PUBLISHED
            and json.dumps(LIVE.describe()) == PUBLISHED
        )

    def test_the_tools_an_agent_lists_are_what_version_4_listed_byte_for_byte(self):
        assert json.dumps(live_mcp.TOOLS) == TOOLS_V4

    def test_every_route_of_the_contract_is_served_and_nothing_else(self):
        routes = set(CONTRACT["routes"])
        json_routes = {f"GET {p}" for p in live_http.GETS} | {
            f"POST {p}" for p in live_http.POSTS
        }
        assert json_routes | {f"GET {p}" for p in SERVED} == routes

    def test_every_route_answers_on_a_session(self, session):
        for op in LIVE.operations:
            body = None if op.verb == "GET" else b"{}"
            req = urllib.request.Request(
                f"http://127.0.0.1:{session.port}{op.path}",
                data=body,
                method=op.verb,
                headers={"Host": f"localhost:{session.port}"},
            )
            with urllib.request.urlopen(req, timeout=ANSWER) as r:
                assert r.status == 200, op.route()
                if op.path == "/events":
                    break  # a stream: it answers and stays open; the last one asked

    def test_the_read_only_routes_answer_with_the_workspace_s_own_names(self, session):
        """GET /drawing, /source/files, /source and /place (DS-1162), their placeholders filled from the session's
        workspace: one diagram, one file, one identity."""
        with open(os.path.join(session.workspace, "diagrams.ds"), "w") as fh:
            fh.write("diagram CL_Sistema {\n  kind: class\n  include: sistema@*\n}\n")
        names = {
            "<diagram>": "CL_Sistema",
            "<file>": "hld.ds",
            "<identity>": "sistema@core::Broker",
        }
        for op in LIVE.operations:
            if op.path.split("?")[0] not in (
                "/drawing",
                "/source/files",
                "/source",
                "/place",
            ):
                continue
            path = op.path
            for k, v in names.items():
                path = path.replace(k, v)
            req = urllib.request.Request(
                f"http://127.0.0.1:{session.port}{path}",
                headers={"Host": f"localhost:{session.port}"},
            )
            with urllib.request.urlopen(req, timeout=ANSWER) as r:
                assert r.status == 200, op.route()
                body = r.read().decode()
                assert (
                    ("<svg" in body)
                    if op.path.startswith("/drawing")
                    else ("hld.ds" in body)
                ), op.route()

    def test_every_tool_is_an_operation_of_the_contract_or_the_door_s_own(self):
        names = [t["name"] for t in live_mcp.TOOLS]
        of_contract = [op.tool.name for op in LIVE.tools()]
        assert set(names) == set(of_contract) | DOOR_TOOLS and len(names) == len(
            set(names)
        )
        assert set(live_mcp.CALLS) == set(names)
        assert all(op.route() in CONTRACT["routes"] for op in LIVE.tools())

    def test_every_command_is_an_operation_of_the_contract_or_the_door_s_own(self):
        words = [op.word.word for op in LIVE.words()]
        assert set(live.COMMANDS) == set(words) | DOOR_COMMANDS and len(words) == len(
            set(words)
        )
        assert all(op.route() in CONTRACT["routes"] for op in LIVE.words())

    def test_a_get_takes_no_body_from_a_tool_or_a_command(self):
        for op in LIVE.operations:
            if op.verb == "GET":
                assert (op.tool is None or op.tool.body({}) is None) and (
                    op.word is None or op.word.body(None) is None
                ), op.route()
