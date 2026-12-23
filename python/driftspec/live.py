"""driftspec-live: a design seen live while it is written.

    python -m driftspec.live serve <workspace> [--port 4747] [--open] [--tests FILE]
                                                                         the viewer in the browser, following the files
    python -m driftspec.live focus <identity>                            take the reader to an identity
    python -m driftspec.live note <identity> <text> [--tone t]           a bubble on an identity (empty text removes it)
    python -m driftspec.live highlight <identity>... [--tone t] [--add]  light identities of any perspective
    python -m driftspec.live clear [notes|highlights|all]
    python -m driftspec.live selection                                   what the reader has selected
    python -m driftspec.live state                                       version, the findings
    python -m driftspec.live mcp [--port 4747]                           the same, as MCP tools over stdio

<workspace> is the design's folder (e.g. design/); the session reads and watches every .ds file below it.
--tests names a JSON file with the tests that cite each verification, as ds render --tests takes it: the viewer shows
them on each one. It is read again whenever the design is loaded.
The design stays text: whoever edits it edits the .ds files. The session watches them, loads the
model on every change and pushes the new state to every page
that follows it. Focus, notes, highlights and the reader's selection go both ways, so the one who
writes and the one who reads point at the same identities.

The contract (CONTRACT, in live_session) is what a client relies on, whether a browser page or an editor's
panel: the routes it calls, the events it receives and the shape of the state. Notes and highlights
are kept in <workspace>/.driftspec/live.json, beside the design and never in it.
"""

# The session is driftcore's (drift_core.live, DS-1071/DS-1072): live_session (the session and its contract),
# live_page (the page around the viewer), live_http (the routes and the server) and live_mcp (the client side and
# the MCP tools), following the tool engine.tool names. ds names itself there; this one is ds's command line, and it
# keeps every name a caller imports from driftspec.live.

from __future__ import annotations

import json
import sys

from drift_core.live import engine
from drift_core.live.live_contract import LIVE, Operation
from drift_core.live.live_http import browser_open, handler_for, serve
from drift_core.live.live_mcp import call, mcp, tool, tools
from drift_core.live.live_page import SHELL
from drift_core.live.live_session import CONTRACT, PORT, STATE, Live

import driftspec

engine.tool = driftspec  # the session follows ds (DS-1072)

__all__ = [
    "CONTRACT",
    "PORT",
    "SHELL",
    "STATE",
    "CitedTests",
    "Live",
    "browser_open",
    "call",
    "handler_for",
    "main",
    "mcp",
    "serve",
    "tool",
    "tools",
]


class CitedTests:
    """ds as the session's tool, with the tests that cite each verification read from a file (REQ-01771-1): every
    version of the design is loaded with them; anything else the session asks is ds's own."""

    def __init__(self, path: str):
        self._path: str = path

    def __getattr__(self, name: str):
        return getattr(driftspec, name)

    def Workspace(self, files) -> driftspec.Workspace:  # noqa: N802 (the name the session asks its tool)
        return driftspec.Workspace(files, tests=self._path)


class Command:
    """One command line: the command, its words, and the options it takes out of them."""

    def __init__(self, argv: list[str]):
        args = list(argv)
        self.port: int = int(self.option(args, "--port", PORT))
        self.tone: str = self.option(args, "--tone", "accent")
        self.tests: str | None = self.option(args, "--tests", None)
        self.add: bool = "--add" in args
        self.args: list[str] = [a for a in args if a != "--add"]
        self.name: str = self.args[0] if self.args else "serve"

    @staticmethod
    def option(args: list[str], flag: str, default):
        """The value after a flag, taken out of the words with the flag; the default when it is not there."""
        if flag not in args:
            return default
        k = args.index(flag)
        value = args[k + 1]
        del args[k : k + 2]
        return value

    def word(self, k: int, default: str) -> str:
        return self.args[k] if len(self.args) > k else default

    def ask(self, op: Operation) -> None:
        """The session's answer to an operation of the contract, printed as JSON."""
        word = op.word
        print(
            json.dumps(
                word.show(call(self.port, op.path, word.body(self))), indent=word.indent
            )
        )


def asking(op: Operation):
    """The command of an operation: its answer asked of the session and printed."""
    return lambda c: c.ask(op)


def serving(command: Command) -> None:
    """serve: a session on the workspace, with the tests of --tests when it is given. The file is read once before it
    starts, so a wrong one is said where the command was written and not in a page."""
    engine.tool = driftspec
    if command.tests is not None:
        try:
            CitedTests(command.tests).Workspace({})
        except (OSError, ValueError) as e:
            sys.exit(f"driftspec-live: {e}")
        engine.tool = CitedTests(command.tests)
    serve(command.word(1, "."), command.port, open_browser="--open" in command.args)


# What each command does with its command line: serving and mcp are this door's own; every other
# command is an operation of the contract, read from it.
COMMANDS = {
    "serve": serving,
    **{op.word.word: asking(op) for op in LIVE.words()},
    "mcp": lambda c: mcp(c.port),
}


def main(argv: list[str] | None = None) -> None:
    command = Command(sys.argv[1:] if argv is None else argv)
    if command.name == "--version":
        print(f"driftspec-live {driftspec.__version__}")
    elif command.name in COMMANDS:
        try:
            COMMANDS[command.name](command)
        except ConnectionError as e:
            sys.exit(f"driftspec-live: {e}")
    else:
        print(__doc__)


if __name__ == "__main__":
    main()
