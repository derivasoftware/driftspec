# Using driftspec

driftspec is one program, `ds`, written in C++. It reads a folder of `.ds` files as one
design and checks it, draws it, and answers questions about it.
Around it there is what an editor and a pipeline need: a language server, a tree-sitter
grammar, a Python package and a live viewer.

## A workspace

A workspace is a folder of `.ds` files, read together. There is no project file and no
import: a name is found wherever it is declared, and the same package may be reopened in as
many files as you like.

```
design/
  shop.ds
  store/Cart.ds
  store/Line.ds
  diagrams/structure.ds
```

Every `.ds` file under the folder belongs to it, in subfolders too. Keep a copy of a design
outside the folder you check: inside it, every entity would be declared twice.

## A first design

A design that checks clean and draws, written as `library/library.ds`:

```ds
package lib {
  requirement REQ-00001-1 {
    title: A member shall borrow a book that is on the shelf
    status: draft
    verification VER-00001-1 {
      title: A test borrows a book on the shelf and one that is lent
      method: test
    }
  }

  module books {
    class Book {
      + title: string
      + lend() -> none
      + giveBack() -> none
    }

    state Book {
      initial OnShelf
      OnShelf -> Lent on lend
      Lent -> OnShelf on giveBack
    }

    class Library {
      @requirement REQ-00001-1
      - owns many shelf: Book
      - find(title: string) -> Book
      + borrow(title: string) -> Book
    }

    sequence Library::borrow {
      self -> self.find(title) -> book
      opt the book is lent / lent {
        fail NotOnShelf
      }
      return book
    }
  }
}

diagram CL_Library {
  kind: class
  include: lib@books
}
```

It checks clean: no finding, nothing open.

```
$ ds check library
19 entities · 0 expected · 25 relations · 0 findings
```

- **Classes live in a module**, and a module in a package: `lib@books::Library` is the class
  `Library` of the module `books` of the package `lib`.
- **A field** is `+|- [owns | refs | shares] [many | optional] name: Type [= default]`; `owns`
  is the default, and a type the design declares links the class to it.
- **A parameter** is `name: Type [= default]`, as the code writes it: `run(cmd: str, timeout: int = 30)`. A call
  may leave out a parameter with a default, so `run(cmd)` and `run(cmd, 10)` are both calls of it. A default may
  stand before a parameter with none, as Python's `f(a=1, *, b)` does: ds takes it as written.
- **A sequence is written beside its method's class**, `sequence Library::borrow`: `self ->`
  calls, `fail` and `return` end it. In `opt <prose> / lent { }` the prose is the condition, and the
  optional `/ lent` names that path as a scenario. Each side of an `alt` is written the same;
  an `attempt { } on <Failure> / name { }` has no condition, and names its handler.
- **A state machine** is `state <Class>`: `initial`, then `From -> To on <event>`, where each
  event is a method of the class.
- **A requirement holds its verification**, and the class that satisfies it carries
  `@requirement` in its body.
- **Nothing is drawn until a diagram is declared**: `diagram` names a `kind` and what it
  includes, and `ds render` draws it by its name. A `sequence` diagram includes a method
  (`lib@books::Library::borrow`), a `state` diagram the class (`lib@books::Book`).

## The commands

These commands run from the folder that holds `library/`; for a design of yours, write its
folder instead, and one of its diagrams (`ds query <folder> diagrams` lists them).

```bash
ds check library                         # the findings, then the counts of the model
ds render library -o library.html        # the whole design in the viewer, one HTML file
ds render library CL_Library -f svg      # one diagram drawn: svg, or text for a terminal
ds render library -f report -o r.html    # the report: every requirement and every diagram, one page
ds render library CL_Library -f csv      # the requirements a diagram shows, as CSV; -f md for a Markdown table
ds query library coverage                # ask the model: what is still open, and more (below)
ds export library                        # the model as JSON, for another tool
ds history library -o history.html       # its versions from git: the last one's page, every box ever, replayed
ds manual                                # this manual; ds manual <chapter>, <kind> or <CODE> for one page
ds skill print                           # this guide and the commands as a skill for an agent (below)
```

A test cites the verification it proves, and `ds` reads no tests. To show them, `ds render`,
`ds export` and `driftspec-live serve` take `--tests` with a JSON file that says which tests cite
each verification, by its identifier with its revision:

```json
{"verifications": {"VER-00001-1": ["tests/test_library.py::test_borrow"]}}
```

```bash
ds render library --tests tests.json -o library.html
```

The viewer shows them on each verification, after the ones its own `tests:` list names, if it has
one, each once. Without the file, a verification that lists none shows none. An identifier the
design does not declare is left out; a file that is not of this shape is an error that says why,
and the command exits with 2. For a repo with argos, `argos evidence tests` writes the file, in
`.argos/evidence/tests.json`.

The report reads top to bottom and prints: the use cases, requirements and constraints as a
tree, each with what realises it, what verifies it and the diagrams that show it, then every
diagram drawn, each with the requirements it shows, in the viewer's colours (`--css` over them).

`ds check` exits with 0 when no finding is an error, with 1 when one is, and with 2 when it is
used wrongly or finds no workspace at the path, so it fits in a pipeline as it is. Every command takes `--help`, and `ds manual commands` lists what
each exit code means.

### Several specs at once: `--with`

`check`, `export`, `render` and `query` read one more workspace with each `--with`: every
workspace given is a **spec**, and all of them are one model. A name written in one spec means
the entity the other declares.

```bash
ds check design --with ../driftcore/design    # driftspec's design and driftcore's, as one model
```

- **A spec is named after its top package**: the package it writes that no other workspace given
  writes. When there is none, or several, it takes its folder's name.
- **An artefact is named by its spec** when more than one is read: `driftcore:REQ-00349-1`. Write
  that form to name another spec's artefact; a bare `REQ-00349-1` is always your own spec's.
- **A spec you did not give is not an error.** A name in it, or `driftcore:REQ-…` with driftcore
  not given, relates nothing and says nothing; a design read alone is complete.
- **`ds query <workspace> specs` lists them**: each spec read with its folder, then every spec a
  name points into that was not given. A misspelt `spec:ID` prefix is not reported, so it shows up
  in this list instead, next to the one you meant.
- **Link your requirements to another spec's parts from your side**: in a requirement or a
  constraint, write the part's kind and its whole name, `@class driftcore@drift@core::finding::Finding`.
  Nothing is copied. With that spec given, the part must be of that kind; not given, the link
  relates nothing and says nothing.
- **What you cannot know is not a finding.** A rule that names a spec not given is not decided;
  a call into one fails with what is not known, so no failure it might raise is "unreached".
- **Two specs with one name are refused** (exit 2), with both folders named: give each a top
  package that only it writes.

### Several files at once: `-j`

`check`, `export`, `render` and `query` take `-j N` (or `--jobs N`): they parse `N` files at the
same time. Without it they parse one at a time.

```bash
ds check design -j8                 # parse eight files at a time
```

- **The output is the same** at any `N`, byte for byte.
- **Only the parsing is shared out.** The steps after it run one at a time, so the gain depends
  on how much of the time your design spends in parsing.
- **`N` is capped** at the number of threads your machine has: `-j4000` is not an error.
- **The number is required.** `-j` alone, `-j0` or a word is bad usage (exit 2).

## How the viewer draws it: `style`

A design can say how its scene looks. A `style` block goes at the top of any file, beside
packages and diagrams, and holds rules: a selector, a colon and a space, then each property and
its value.

```ds
package shop {
  module cart {
    class Cart {
      - lines: int
    }
  }
  module pay {
    class Card {
    }
  }
}
style {
  in shop@pay: dim              // the payments, out of the way
  id shop@cart::Cart: layout table, bold
  tag abstract: italic
  link realises: draw arrow, color #4f8f7a
}
```

- **driftcore reads the rules, not ds.** The language is the same for every layer: the core's,
  ds's, the design's, an agent's and the reader's. A later layer wins. Within a layer the more
  specific rule wins, then the one written later.
- **The selector** is a mix of `role`, `node`, `kind`, `tag`, `visibility`, `in` and `id`. A
  relation's rule starts with `link`, then `kind`, `role`, `from` or `to`. `tag w` matches any
  value and `tag w=v` only that value. `|` gives alternatives: `kind class|enum`.
- **Several blocks** form the design's layer by file and by line. With `--with`, your own
  workspace's blocks come last, so they win.
- **A rule that cannot be read** is an error, E-STYLE-RULE, where it is written. It is left out
  and the other rules are read:

```ds wrong
style {
  colour shop@cart: bold
}
```

- **A rule that matches nothing** is no finding. `ds render` writes the page and warns on its
  error output: `warning: design/style.ds:3: the rule "id shop@gone" matches nothing`.

## Findings

A finding has a code, a place and a sentence: `E-…` is an error, `W-…` a warning. `ds manual
W-REF-UNDECLARED` says what one means and what to do about it; `ds manual codes` lists them
all.

```
store/Cart.ds:4:7  W-REF-UNDECLARED  requirement SREQ-00009-1 is referenced by shop@store::Cart but declared nowhere in the workspace
```

A file that does not parse is reported at each place it stops (`E-SYNTAX`), and what parses
around those places still reaches the model; fix them from the first. A member carries its
mark, `+` public, `-` private or `#` protected, and a name is written in ASCII letters, digits,
`_` and `-`.

The last line of `ds check` counts the model: its entities, the names it uses and nobody
declares (`expected`: what an annotation, a sequence's subject or a link names, each one a
`W-REF-UNDECLARED`; a name in a type, a base or a call is text and is not counted), its relations
and its findings.

## What is still open: coverage

A finding says something is wrong. Coverage says something is not done yet: an approved
requirement that nothing verifies, an interface
operation with no sequence that says how it is handled, an outcome of a use case with no
scenario. A design written halfway is not a wrong design, so coverage never makes `ds check`
fail; it is kept apart, and `ds check` only counts it and says where to read it. For example, a
design with an approved requirement and an operation, in `design/shop.ds`:

```ds
package shop {
  requirement REQ-00001-1 {
    title: A customer shall buy an item
    status: approved
  }

  interface shell {
    kind: cli
    operation buy(item: string) -> int {
      @requirement REQ-00001-1
      command: shop buy <item>
    }
  }
}
```

```
$ ds check design
4 entities · 0 expected · 4 relations · 0 findings · 2 open
2 open items of coverage: ds query design coverage lists them
$ ds query design coverage
W-REQ-NO-VERIFICATION  design/shop.ds:2:3  REQ-00001-1 is approved and nothing verifies it
W-OPERATION-NO-BEHAVIOUR  design/shop.ds:9:5  shop@shell::buy has no sequence that says how it is handled
```

When nothing is open, the counts line ends at the findings and `ds query design coverage`
prints nothing. A requirement counts once it is approved: a draft is not a promise yet. In
`ds check --json` the open items are the list `coverage`, each with `"severity": "coverage"`,
and the live viewer shows them in a folded section of their own. `ds manual codes` marks every
code of coverage as such.

## Adding to a design you did not write

A package or a module reopens in any file, so a change can live in a file of its own. A class
written again with only annotations in its body is the same class, linked to one more thing:

```
design/shop.ds        the design as it was, untouched
design/discount.ds:

package shop {
  module store {
    requirement REQ-00002-1 {
      title: The cart shall lower its total by a discount
      status: draft
    }

    class Cart {
      @requirement REQ-00002-1
    }
  }
}
```

`ds query design relations REQ-00002-1` then shows the cart satisfying it. A new member is
written where the class is defined: a second definition of one entity is a finding.

## Asking the model

`ds query <workspace> <question> [subject]` answers one question about the design, a line per
answer, and `--json` gives the same as data. The subject is an identity as the design writes
it: `shop@sales@desk::Desk` for a class, `REQ-00001-1` for a requirement or any artefact (an
artefact is named by its id alone, with no package).

| Question | Asked of | Answers |
|---|---|---|
| `diagrams` | nothing | every diagram, with its kind |
| `entities [scope]` | a package, module or class, or nothing | what it holds, one level down; `shop@*` lists all it holds at any depth |
| `relations <id>` | anything | every relation it takes part in, both ways |
| `artefacts <id>` | a piece of the design | the requirements it satisfies and what verifies them |
| `behaviours <id>` | an operation | its sequence and each scenario apart |
| `shows <diagram>` | a diagram | what the diagram draws |
| `failures <operation>` | an operation | the failures that can escape it, and where from |
| `findings [file \| id]` | a file, an identity, or nothing | the findings in a file, or of an entity and everything it holds |
| `coverage [file \| id]` | a file, an identity, or nothing | what is still open in a file, or of an entity and everything it holds |
| `coupling` | nothing | which boxes depend on which, and through what |
| `names` | nothing | the names that link nothing and look like one the design declares: a misspelt type or receiver |
| `specs` | nothing | the specs read, each with its folder, then the specs names point into that were not given |
| `walkthroughs [walkthrough]` | a walkthrough, or nothing | every walkthrough with its title, or the steps of one |

In `relations`, `->` means the subject points at the other entity and `<-` that the other
points at the subject. With `--json`, an answer of `relations` also says the relation's two ends, `from`
and `to`, as the model holds them.

- **What depends on a class** is asked with `relations`: a field links its class to the type
  (`owns`, `refs` or `shares`), and a method that takes or gives a type uses it. Between
  modules, `coupling` sums it up.
- **What a class answers for** is asked with `artefacts`, of the class: its methods and
  sequences answer for the class's requirements. A `@requirement` in a method's body answers
  for that method only.
- **An identity** is the package, `@` the module, then `::` down: the method
  `lib@books::Library::borrow`, its sequence `lib@books::Library::borrow::sequence`.

```
$ ds query library relations lib@books::Book
contains  lib@books  <-
contains  lib@books::Book::title  ->
contains  lib@books::Book::lend  ->
contains  lib@books::Book::giveBack  ->
behaviour-of  lib@books::Book::state  <-
uses  lib@books::Library::borrow  <-
uses  lib@books::Library::find  <-
owns  lib@books::Library::shelf  <-
$ ds query library artefacts lib@books::Library
satisfies  REQ-00001-1
verified-by  VER-00001-1  REQ-00001-1
```

## Building it

```bash
cmake -S . -B build && cmake --build build -j 4
ctest --test-dir build
```

The binary is `build/ds`. It needs a C++17 compiler, CMake 3.21 or later and git to build, and
nothing at run time. The build fetches driftcore from deriva's GitLab
(gitlab.semantiqa.dev/deriva/drift/driftcore) at the release `CMakeLists.txt` pins, which needs
access to it, and every other library at a pinned version.
`pip install .` from a checkout builds the same `ds` and puts it in the environment's scripts,
beside the Python package. On
Windows, from the Developer Command Prompt of Visual Studio 2022 (its Build Tools are enough):

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

## For an agent: a skill

`ds skill` gives an agent this manual as a skill, a `SKILL.md` in the Agent Skills format: its
name and when to use it, then this guide, every command with its exit codes, and the index of
the manual.

```bash
ds skill install                  # writes ~/.claude/skills/driftspec/SKILL.md, making the folder
ds skill install --dir skills/ds  # writes skills/ds/SKILL.md instead
ds skill print                    # the same text on stdout, for the agent to put where it decides
```

The skill is made from the manual of the `ds` that writes it, so it says what `ds manual` says.
After `ds` is updated, `ds skill install` writes it again: it replaces a `SKILL.md` already in the
folder without asking, so keep your own notes in another file beside it. `ds manual skill` shows the same page.

## In your editor: the language server

`driftspec-lsp` is the language server, on stdio. It checks the design a file belongs to once
the typing pauses and gives diagnostics, go to definition, references, hover, completion and
symbols. Two commands draw what is under the cursor: `driftspec.draw` as text and
`driftspec.view` in the viewer.

```bash
pip install ".[lsp]"      # from a checkout of the repository; lsp adds the server
driftspec-lsp
```

Any editor that speaks the Language Server Protocol can start it for files ending in `.ds`.

It keeps each design loaded and loads it again once the typing pauses, reading again only the
files that changed: the diagnostics of an edit arrive in under a second on driftspec's own design.
Each one spans the name or the stretch of text the finding is about. The first
hover, definition or completion after a change takes longer, since it reads the whole model
again. An error shows as an error and a warning as a warning.

## Syntax: the tree-sitter grammar

The language is a tree-sitter grammar (`grammar/`), with its queries for highlighting and
folding (`grammar/queries/`). An editor with tree-sitter, such as Neovim, loads it as any other language, and the
playground colours its editor with the same grammar, compiled to WebAssembly.

What that grammar accepts, all of it, rule by rule: `ds manual syntax`, made from the grammar itself.

## From Python

`driftspec` is the engine as a Python package, in the same process (`import driftspec`).

```python
import driftspec

model = driftspec.load("library")
model.find("lib@books::Library").kind           # 'class'
driftspec.check("library").errors               # how many of the findings are errors
driftspec.render("library", "CL_Library", "text", 120)

ws = driftspec.Workspace("library")             # loaded once, asked as often as needed
ws.reload("library")                            # after a change: loaded again in place
driftspec.severities()                          # each severity: whether it fails, how an editor shows it
```

## From C++

A C++ program can hold a loaded workspace (`drift::ds::api::Workspace`) and read its model with
`model()`. That answer is a read-only view, not a copy: you read the engine's own model and cannot
change it.

A view is good until that workspace loads its files again. `reload`, `run` and `prepare` can each
do that, so ask for `model()` again after any of them. A view also ends when its workspace is
destroyed or moved. Copy what you want to keep.
Text answers, such as `find` or `exportModel`, are copies and stay as they were.

## A design seen live

`driftspec-live serve design --open` opens the viewer in the browser and draws the design
again on every save, where you were looking, with the findings beside it. Pass the design's
folder: everything below it is read and watched. With `--tests tests.json` each verification
shows the tests that cite it, as with `ds render`; the file is read again each time the design is.

Errors are red and warnings amber, and the findings count at the top says how many fail, with
the rest beside it. Coverage, what is not written yet (a requirement nothing verifies, an
operation with no sequence), has a folded section of its own. The rules panel lists each rule
with what breaks it and the problems written in it.

An agent can point at the design through the same contract, served as MCP tools:

```bash
claude mcp add driftspec-live -- driftspec-live mcp
```

### What changed: the Delta tab and `ds delta`

The live viewer's **delta** tab, beside structure, behaviour and logic, reads the design's
versions from git and shows what each one changed. Across the top, a chart of the whole line:
one bar per version, stacked by kind of change (added, changed, renamed, revised, merged,
moved, removed). Pick a bar, or step with ← and →, and the version's boxes are drawn before and after,
with its title, author, date and the list of what changed beside them. **diff** shows the boxes
one version touched; **global** shows every box the design ever held, and **replay** plays the
line from the start. The session reads the line once, in the background, when it starts; until
it is read the tab says so, and it shows the line by itself when it is ready. On a design with
a hundred versions this takes a few seconds.

The same answers, outside the viewer:

```bash
ds delta changes old/design design       # what changed between two copies, as JSON; W-REVISION-STALE on an
                                         # approved artefact changed under the same revision
ds delta match old/design design         # which element of the first became which of the second
ds history design -f line                # the Delta tab's data, one JSON line per version
```

`ds delta` compares two folders, so a version from git is first copied out, for example
`git archive <commit> design | tar -x -C old`. `ds history` reads git by itself, and takes a
range (`<from>..<to>`) to read only part of the line.

## The playground

The playground (`playground/`) is a site whose editor is driftspec compiled to WebAssembly: it
runs in the browser, with no server behind it. On its pages, every example of this manual opens
in the editor with one click.
