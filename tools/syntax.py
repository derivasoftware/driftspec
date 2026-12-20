#!/usr/bin/env python3
"""The language's whole syntax, formally, made from the grammar ds parses with (DS-177).

Reads grammar/src/grammar.json, the grammar tree-sitter generates from grammar/grammar.js, and writes
doc/manual/07-syntax.md: every rule as a W3C EBNF production, grouped for a reader. ds embeds the page as
`ds manual syntax` (DS-272's guides). --check compares instead of writing, and fails when the page is not what the
grammar makes: tests/system/python/test_syntax_page.py runs it.

Every rule of the grammar is placed in one section below; a rule the grammar gains and this file does not place
stops the generation, so the page never leaves a rule out.
"""

from __future__ import annotations

import argparse
import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
GRAMMAR = ROOT / "grammar/src/grammar.json"
PAGE = ROOT / "doc/manual/07-syntax.md"
WIDTH = 110

SECTIONS = [
    (
        "A file, its packages and modules",
        "What a file holds at the top, and what a package, a module and a deployment take.",
        [
            "source_file",
            "package",
            "_package_item",
            "module",
            "deployment",
            "_module_item",
        ],
    ),
    (
        "Artefacts",
        "Requirements, verifications, constraints and use cases, with their outcomes.",
        ["requirement", "verification", "constraint", "usecase", "outcome"],
    ),
    (
        "Interfaces",
        "An external interface and its operations.",
        ["interface", "operation"],
    ),
    (
        "Classes, enums and functions",
        "The low-level structure: a class and its members, an enum, a free function.",
        [
            "class",
            "template_params",
            "template_param",
            "operator_set",
            "operator_item",
            "operator_symbol",
            "class_body",
            "method",
            "method_modifier",
            "attribute",
            "ownership",
            "member_name",
            "operator",
            "member_body",
            "visibility",
            "parameters",
            "parameter",
            "starred_name",
            "default_value",
            "guard",
            "guard_body",
            "enum",
            "enum_value",
            "function",
            "_fails",
            "failures",
        ],
    ),
    (
        "Sequences",
        "Behaviour as messages in order, and the frames around them.",
        [
            "sequence",
            "overload_types",
            "_sequence_item",
            "participant",
            "local",
            "message",
            "return",
            "fail",
            "arguments",
            "argument",
            "loop",
            "alt",
            "else_if",
            "opt",
            "_branch_name",
            "group",
            "ref",
            "attempt",
            "handler",
            "condition",
        ],
    ),
    (
        "State machines",
        "A class's states and transitions, or an interface's navigation.",
        [
            "state",
            "state_rule",
            "state_literal",
            "view",
            "initial",
            "final",
            "transition",
        ],
    ),
    (
        "Rules and definitions",
        "Statements over the model, and the relations derived from others.",
        [
            "rule",
            "rule_for",
            "range",
            "rule_where",
            "rule_holds",
            "rule_never",
            "definition",
            "definition_case",
            "_literals",
            "literal",
            "relation_atom",
            "_relation_word",
            "kind_atom",
            "in_atom",
            "compare_atom",
            "_term",
            "boolean",
            "property_term",
            "field_term",
            "arg_atom",
            "call_atom",
            "has_atom",
            "_kind_word",
        ],
    ),
    (
        "Diagrams and walkthroughs",
        "The views asked of the model, a walkthrough's steps and a table's columns.",
        [
            "diagram",
            "walk_step",
            "column",
            "column_field",
            "column_related",
            "column_holds",
        ],
    ),
    (
        "Style blocks",
        "The presentation layer's rules of a design, at the top of a file: taken whole, read by driftcore (DS-1336).",
        ["style", "style_body"],
    ),
    (
        "Annotations, fields and names",
        "What every body shares: an annotation, a field, a name, a number.",
        [
            "annotation",
            "field",
            "line_text",
            "qualified_name",
            "package_prefix",
            "spec_prefix",
            "number",
            "string",
            "name",
            "comment",
        ],
    ),
]

EXTERNAL = {  # the tokens the scanner reads (grammar/src/scanner.c), said in words
    "type": "a type as the code writes it: brackets <> [] () nest; at the top level it ends at , ) ] > = { } a "
    "newline, a lone `:`, `->`, `<<`, `//` or the word `fails`",
    "block_text": "the lines after `key:` on its own line, indented deeper than the key: a field's longer value",
    "error_sentinel": None,  # the scanner's own guard, never written
}

SAID = {  # a token the grammar writes as a regular expression, said in words under its production
    "line_text": "the rest of the line, up to a `//` comment: a field's value, with no quotes and no escapes",
    "name": "a letter or `_`, then letters, digits and `_`; parts joined by `-` (REQ-00001-1, sort-by)",
    "number": "an integer or a decimal, negative with `-`",
    "string": "text between double quotes, on one line",
    "guard_body": "the text of a guard, up to its `]`, on one line",
    "condition": "the text of a condition, up to its `{` or a `//` comment, on one line",
    "comment": "`//` and the rest of the line",
}

HEAD = """# Syntax

<!-- made by tools/syntax.py from grammar/src/grammar.json; do not edit: run tools/syntax.py after the grammar changes -->

What may be written in a `.ds` file, rule by rule: the grammar ds parses with, as productions. A guide
(`ds manual structure`, `behaviour`, ...) says what each thing means and shows it in use; a kind's page
(`ds manual class`) its fields and an example. This page says only what is well formed, and all of it.

How to read it (W3C EBNF):

- `a ::= ...` defines `a`. A name in a production is another production; `"text"` is written as is.
- `x?` is optional, `x*` repeats zero or more times, `x+` one or more; `a | b` is either; `( )` groups.
- `/.../` is a token written as a regular expression; `/* ... */` under it says the same in words.
- Between any two tokens there may be spaces, tabs, newlines and `// comments`: none of them is shown.
- A word in quotes is a keyword only where a production writes it: elsewhere it is an ordinary name
  (`+ abstract: bool` is an attribute called `abstract`, BOK-00004-1).
"""


def name_of(rule: str) -> str:
    return rule.lstrip("_")


def render(node: dict) -> tuple[str, str]:
    """The text of a node, and its shape: atom, seq or choice (what a postfix or a neighbour needs parenthesised)."""
    kind = node["type"]
    if kind == "STRING":
        value = node["value"]
        return ("'" + value + "'" if '"' in value else json.dumps(value)), "atom"
    if kind == "PATTERN":
        return "/" + node["value"] + "/", "atom"
    if kind == "SYMBOL":
        return name_of(node["name"]), "atom"
    if kind == "BLANK":
        return "", "atom"
    if kind in (
        "FIELD",
        "PREC",
        "PREC_LEFT",
        "PREC_RIGHT",
        "PREC_DYNAMIC",
        "TOKEN",
        "IMMEDIATE_TOKEN",
        "ALIAS",
    ):
        return render(
            node["content"]
        )  # an alias shows what is written; a field, a precedence or a token adds nothing
    if kind == "SEQ":
        parts = [r for r in (render(m) for m in node["members"]) if r[0]]
        if len(parts) == 1:
            return parts[0]
        return " ".join(f"({t})" if s == "choice" else t for t, s in parts), "seq"
    if kind == "CHOICE":
        members = node["members"]
        optional = any(m["type"] == "BLANK" for m in members)
        parts = [render(m) for m in members if m["type"] != "BLANK"]
        if optional:
            inner = (
                parts[0]
                if len(parts) == 1
                else (" | ".join(t for t, _ in parts), "choice")
            )
            return postfix(inner, "?"), "atom"
        if len(parts) == 1:
            return parts[0]
        return " | ".join(t for t, _ in parts), "choice"
    if kind == "REPEAT":
        return postfix(render(node["content"]), "*"), "atom"
    if kind == "REPEAT1":
        return postfix(render(node["content"]), "+"), "atom"
    raise SystemExit(
        f"tools/syntax.py: a grammar node of type {kind} it does not know how to write"
    )


def postfix(rendered: tuple[str, str], op: str) -> str:
    text, shape = rendered
    return (text if shape == "atom" else f"({text})") + op


def production(rule: str, body: dict) -> str:
    """One production, its alternatives one to a line when it is long."""
    head = f"{name_of(rule)} ::= "
    text, shape = render(body)
    said = f"\n    /* {SAID[rule]} */" if rule in SAID else ""
    if len(head) + len(text) <= WIDTH or shape != "choice":
        return head + text + said
    while body["type"] != "CHOICE":  # the choice under a precedence or a field
        body = body["content"]
    alternatives = [render(m)[0] for m in body["members"] if m["type"] != "BLANK"]
    pad = " " * (len(head) - 2)
    return (
        head
        + alternatives[0]
        + "".join(f"\n{pad}| {a}" for a in alternatives[1:])
        + said
    )


def page(grammar: dict) -> str:
    rules = grammar["rules"]
    placed = [r for _, _, names in SECTIONS for r in names]
    missing = [r for r in rules if r not in placed]
    unknown = [r for r in placed if r not in rules]
    if missing or unknown:
        raise SystemExit(
            f"tools/syntax.py: place every rule of the grammar in one section; not placed: {missing}; "
            f"placed but not in the grammar: {unknown}"
        )
    externals = [e["name"] for e in grammar.get("externals", [])]
    unsaid = [e for e in externals if e not in EXTERNAL]
    if unsaid:
        raise SystemExit(
            f"tools/syntax.py: say in words what the scanner's token reads: {unsaid}"
        )
    said = [e for e in externals if EXTERNAL[e]]
    words = {1: "One token is", 2: "Two tokens are", 3: "Three tokens are"}.get(
        len(said), f"{len(said)} tokens are"
    )
    out = [HEAD, f"{words} read by the scanner, not by a production:\n"]
    out += [f"- `{e}`: {EXTERNAL[e]}." for e in said]
    for title, what, names in SECTIONS:
        out.append(
            f"\n## {title}\n\n{what}\n\n```\n"
            + "\n".join(production(r, rules[r]) for r in names)
            + "\n```"
        )
    return "\n".join(out) + "\n"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument(
        "--check",
        action="store_true",
        help="compare with the page instead of writing it",
    )
    args = parser.parse_args()
    text = page(json.loads(GRAMMAR.read_text(encoding="utf-8")))
    if args.check:
        if PAGE.read_text(encoding="utf-8") != text:
            print(
                f"{PAGE.relative_to(ROOT)} is not what the grammar makes: run tools/syntax.py",
                file=sys.stderr,
            )
            return 1
        return 0
    PAGE.write_text(text, encoding="utf-8")
    return 0


if __name__ == "__main__":
    sys.exit(main())
