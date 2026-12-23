<picture>
  <source media="(prefers-color-scheme: dark)" srcset="doc/assets/banner-dark.svg">
  <img src="doc/assets/banner-light.svg" alt="driftspec, by deriva" width="480">
</picture>

driftspec is a language for writing the design of a piece of software as text, and `ds`, the
tool that reads it. You write requirements, classes, interfaces, sequences, state machines and
rules in `.ds` files; `ds` reads every file of a folder as one model, checks that the parts agree
with each other, and draws the diagrams from that same model. A diagram is never drawn by hand,
so it cannot drift from the design.

```
package shop {
  module store {
    requirement REQ-00001-1 {
      title: A cart shall charge its total to a card
    }

    class Cart {
      + total() -> int
      + checkout(card: Card) -> bool {
        @requirement REQ-00001-1
      }
    }
    class Card {
      + pay(amount: int) -> bool
    }

    sequence Cart::checkout {
      -> total() -> amount
      self -> card.pay() -> paid
      return paid
    }
  }
}

diagram SEQ_Checkout {
  kind: sequence
  include: shop@store::Cart::checkout
}
```

```console
$ ds check shop
shop/shop.ds:19:7  E-MSG-ARITY  shop@store::Card::pay takes 1 parameter, 0 given
13 entities · 0 expected · 16 relations · 1 finding
```

```console
$ ds render shop SEQ_Checkout -f text

     ╭────────╮            ╭────────────╮      ╭────────────╮
     │ caller │            │ self: Cart │      │ card: Card │
     ╰────────╯            ╰────────────╯      ╰────────────╯
          ┆                       ┆                   ┆
          ┆ checkout(card: Card)  ┆                   ┆
          ┆──────────────────────▶┆                   ┆
          ┆                       ┆                   ┆
          ┆                       ┆──┐ total()        ┆
          ┆                       ┆◀─┘                ┆
          ┆                       ┆                   ┆
          ┆                       ┆┄┄┐ amount         ┆
          ┆                       ┆◀┄┘                ┆
          ┆                       ┆       pay()       ┆
          ┆                       ┆──────────────────▶┆
          ┆                       ┆       paid        ┆
          ┆                       ┆◀┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┆
          ┆         paid          ┆                   ┆
          ┆◀┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┄┆                   ┆
          ┆                       ┆                   ┆
```

## What it does

- **Checks the design as a whole.** A message sent to a method that does not exist, or with the
  wrong arguments; a call that goes around the interface a box offers; a state that nothing
  leads to; a requirement that nothing verifies: each is a finding with a code, a place and an
  explanation (`ds manual <code>`).
- **Draws it.** Class, interface and requirement diagrams, module maps, sequences, calls, call trees and
  callers, state machines, tables, tours and walkthroughs
  are views of the model, as SVG, text or one self-contained HTML page with every diagram in it.
- **Reads it in three perspectives.** Structure (what the parts are), behaviour (what they do)
  and logic (the rules they must keep), on one map, so that touching a box shows what it holds,
  calls and uses.
- **Joins requirements, design and tests.** A requirement is satisfied by the design that names it,
  and verified by a verification that names the tests.
- **Reads the code's own types.** A type is written as your code writes it, `std::vector<Line>`,
  `list[Line]`, `Line | None`, whatever the language; a package or a module says which one its code
  is in with `language: cpp` (any language, one lowercase word), and what it holds is in the same
  unless it says otherwise. ds checks the name (`W-LANGUAGE-UNKNOWN`) and hands each box's language
  to the tools that read the code beside the design.

driftspec checks the design, not the code: whether the code does what the design says is outside
this tool.

## Getting it

Each [release](https://github.com/derivasoftware/driftspec/releases) carries one Python wheel per
platform, for any Python 3.10 or later. The wheel gives the `ds` command, the Python package, the
language server (`driftspec-lsp`) and the live session (`driftspec-live`):

| Platform | Wheel |
|---|---|
| Linux x86-64, glibc 2.28 or later | `driftspec-<version>-cp310-abi3-manylinux_2_27_x86_64.manylinux_2_28_x86_64.whl` |
| Linux x86-64, musl (Alpine) | `driftspec-<version>-cp310-abi3-musllinux_1_2_x86_64.whl` |
| Windows x86-64 | `driftspec-<version>-cp310-abi3-win_amd64.whl` |
| macOS 13.3 or later, Apple silicon | `driftspec-<version>-cp310-abi3-macosx_13_0_arm64.whl` |

driftspec is not on PyPI: install the downloaded wheel with pip. The `[lsp]` extra adds what the
language server needs.

```bash
pip install "driftspec-<version>-cp310-abi3-<platform>.whl[lsp]"
ds --version
```

The `ds` command alone, without Python, is in `ds-linux-x86_64.tar.gz`, `ds-windows-x86_64.zip`
and `ds-macos-arm64.tar.gz`. There are no builds for ARM Linux, ARM Windows or Intel Macs; build
from source there.

To build from a checkout you need a C++17 compiler, CMake 3.21 or later and git. The build fetches
what it needs: driftcore, the drift family's language-free core, at the release pinned in
`CMakeLists.txt` (`fleet_package(driftcore …)`), and the other libraries at pinned versions.
`CMakeLists.txt` names driftcore on [deriva's GitLab](https://gitlab.semantiqa.dev/deriva/drift/driftcore);
from anywhere else, pass these two definitions to take the same commit from
[GitHub](https://github.com/derivasoftware/driftcore) instead:

```bash
pip install ".[lsp]" -C cmake.define.FLEET_GIT=https://github.com/derivasoftware -C cmake.define.FLEET_PINNED=ON   # ds and the Python package
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DFLEET_GIT=https://github.com/derivasoftware -DFLEET_PINNED=ON
cmake --build build -j 4 --target ds                   # ds alone
cmake --install build --prefix ~/.local                # ds into ~/.local/bin
```

The same applies to `pip install driftspec` when pip builds it from the source distribution: pass the
two `-C cmake.define…` settings.

Each release is built and tested on GitHub on Linux, Windows and macOS. Before they are attached,
the wheels for Linux (glibc), Windows and macOS are installed and tried on a clean machine of their
platform with Python 3.10 and 3.13, and each `ds` archive is tried there too, the Linux one also on
Debian 12, Ubuntu 22.04 and Rocky Linux 9. The [using guide](doc/manual/05-using.md#building-it) has the details.

## First steps

```bash
ds check examples/hola                  # the findings, then the counts of the model
ds render examples/hola -o hola.html    # every diagram of the design in one page
ds render examples/hola SEQ_Greet -f svg -o greet.svg
ds manual                               # how each kind is written, what each finding means
```

`examples/` holds six designs that check clean: `c-inih`, a small INI parser in C and the
program that reads its settings with it, drawn as a C architect reads a system (its modules, who
calls whom, call trees, callers) with a walkthrough in that order; `inih`, the same library as its
module map; `lending`, a library that lends, written from its requirements down; `hola`, a
greeting service in four boxes; `shop`, a shop from the requirement to the
code, with a walkthrough; and `states`, a connection whose state machine is checked.

## Learning the language

The manual comes with the tool (`ds manual <topic>`) and lives in [`doc/manual/`](doc/manual):

1. [Intent](doc/manual/01-intent.md): requirements, verifications, constraints and use cases.
2. [Structure](doc/manual/02-structure.md): packages, the high-level design, interfaces,
   classes and their relations, functions and the module map.
3. [Behaviour](doc/manual/03-behaviour.md): sequences, branches, scenarios and failures; calls,
   call trees and callers.
4. [Logic](doc/manual/04-logic.md): rules and state machines.
5. [Using driftspec](doc/manual/05-using.md): the commands, editors, Python and the live viewer.
6. [Walkthroughs](doc/manual/06-walkthroughs.md): a reader taken through the design one step
   at a time.

Every example in the manual is checked by the tests. The `playground/` folder builds a site with
an editor in the browser, the engine compiled to WebAssembly, and twenty-five guided lessons.

## Commands

| Command | What it gives |
|---|---|
| `ds check <workspace> [--json] [-j N]` | The findings, then the counts of the model. Exits 1 when there is an error. |
| `ds render <workspace> [diagram] [-f html\|svg\|text\|json\|...] [-o file] [--tests file] [-j N]` | The viewer of the whole model, or one diagram drawn. |
| `ds query <workspace> <question> [subject] [--json] [-j N]` | Answers about the model: diagrams, entities, relations, behaviours, findings, coupling and more. |
| `ds export <workspace> [--tests file] [-j N]` | The model as JSON, with its metamodel. |
| `ds manual [topic] [--json]` | The manual: its chapters, each kind, each finding code, the commands and their exit codes. |
| `ds skill print\|install [--dir path]` | A skill on how to use `ds`, made from the manual, for an agent: printed, or written as `SKILL.md` (in `~/.claude/skills/driftspec` unless `--dir` says). |

`--tests file` shows on each verification the tests that cite it, from a JSON file:
`{"verifications": {"VER-00001-1": ["tests/test_cart.py::test_total"]}}`.

`-j N` parses `N` files at once, one unless you ask, capped at the machine's threads. The output is
the same at any `N`.

## Editors, Python and agents

- **Language server.** `driftspec-lsp` keeps each design loaded and checks it again once the
  typing pauses, so the diagnostics of an edit arrive in under a second on driftspec's own design
  (30 files), each over the name or the span it is about. It
  gives definition, references, hover, completion and symbols, and draws what is under the cursor.
  Any editor that speaks LSP can run it on `.ds` files; the tree-sitter grammar in `grammar/`,
  with its highlight and fold queries, colours them.
- **Python.** The engine is also a Python package that runs in the same process:

  ```python
  import driftspec
  model = driftspec.load("examples/hola")
  driftspec.check("examples/hola").errors        # 0
  print(driftspec.render("examples/hola", "CL_Hola", "text", 120))
  ```

- **A design seen live.** `driftspec-live serve design --open` keeps the viewer open in the
  browser and draws the design again on every save, errors in red and warnings in amber, with
  coverage (what is not written yet) in a section of its own. A person or an agent can point at
  it: take the reader to an element, highlight elements and leave notes. `driftspec-live mcp` serves the
  same as MCP tools, so an agent such as Claude Code can use it:

  ```bash
  claude mcp add driftspec-live -- driftspec-live mcp
  ```

  The agent names the design itself, with the tool `live_open`.

## driftspec's own design

The design of driftspec is written in driftspec, in [`design/`](design): over six thousand entities
that `ds check design` reads in a fraction of a second. It is the largest example there is.

## Repository

| Folder | What is in it |
|---|---|
| `grammar/` | The tree-sitter grammar and its generated parser. |
| `include/drift/ds/`, `src/ds/` | The engine: model, bind, check, query, and what driftspec draws. It builds on driftcore ([notices](THIRD_PARTY_NOTICES.md)), the drift family's language-free core, which parses, lays out, draws and writes for it. |
| `app/ds/` | The `ds` command line. |
| `python/` | The Python package, the language server and the live session. |
| `viewer/` | The viewer page compiled into `ds`, and its themes. |
| `playground/` | The site: editor, lessons and docs, with the engine in WebAssembly. |
| `examples/` | Designs to start from. |
| `tests/` | Unit and system tests, and the corpora that hold each rule's expected findings. |

To build and run every test (the viewer's tests need Node.js; `npm ci` installs what they use):

```bash
npm ci
cmake -S . -B build && cmake --build build -j 4
ctest --test-dir build
```

After editing the grammar, regenerate the parser with `tree-sitter generate` in `grammar/`, and run its corpus with
`tree-sitter test` there. The tree-sitter CLI 0.26.12 reproduces the committed `src/parser.c` byte for byte, apart from
the version it copies from `tree-sitter.json`.

## Contributing

How to build, test and send a change: [`CONTRIBUTING.md`](CONTRIBUTING.md). A security problem is reported privately:
[`SECURITY.md`](SECURITY.md).

## Licence

Apache License 2.0 ([`LICENSE`](LICENSE)), copyright 2026 ARGOSQA SLU (deriva). The grammar in
`grammar/` is MIT ([`grammar/LICENSE`](grammar/LICENSE)), so that editors and other tools can
take it freely. The third-party code compiled into what driftspec ships, and its licences, are
listed in [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).
