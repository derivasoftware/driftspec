# The identity gate's own inputs (DS-577, B6)

What `tools/identity.py` compares beyond the repository's workspaces:

- `probe-escapes/`, `probe-invalid-utf8/`: DS-396's probes of JSON fidelity, a title with every character JSON
  escapes and a file that is not UTF-8. They are written byte by byte on purpose: pre-commit leaves this folder alone.
- `probe-rule-claims/`: the rules and definitions the generated checks of rules read (DS-596, DS-1087): a rule with no
  claim, two, one that holds and one that never, one claim whose text has a `;` in it (one claim to ds, DS-1088), a
  definition with no case and one with a case. The corpus had none, so the identity gate compared nothing for them.
- `probe-walk-depth/`: the diagrams and walkthroughs the generated W-DIAGRAM-DEPTH and W-WALK-EMPTY read (DS-596): depths
  at the int's bound and past it, with leading zeros, a sign and a word; a walkthrough with its steps, one with none,
  steps that show or say nothing. The corpus had no walkthrough, so a generated check that said every walkthrough
  had no step (DS-1096) passed the gate. ds runs the generated W-WALK-EMPTY since DS-1096's fix.
- `probe-cycles/`: the refines and inherits the generated E-REFINES-CYCLE and E-INHERITANCE-CYCLE walk (DS-596): a
  cycle through REQ and SREQ, use cases, a cycle entered from outside it at a node not its first by id (rotation), one
  set of ids with many cycles (said once per set), cycles that share an edge, a self-refines (no edge), a use case's
  base nobody declares (expected, no edge). audit had one of each.
- `probe-notes/`: a `note:` in the body of every kind that has one (DS-255): package, requirement, verification,
  constraint, use case, interface, operation, module, enum, function, module variable, class, method, attribute,
  operator, rule, definition, state, sequence, a loop in it, diagram. The corpus had none, so nothing compared how a
  note is kept, exported and asked for; a frame's was dropped and an enum's did not parse.
- `probe-never-matches/`: rules that can never match (DS-1201 T4-1): a relation that never leaves its kind, a where whose
  definition's only case never matches, a rule that holds, and a table of their `holds`. The core's validator keys such
  a body by its address, so ds must hand it its own formulas; a copy would turn "not evaluated" into "holds" here.
- `probe-walk-table/`: walkthrough steps on tables (DS-921): a row of a written table lit by its requirement, a row of
  a machine's table by its operation, and a step that lights what no row stands for. No workspace of the corpus had a
  step on a table, so nothing compared how a table's rows carry their identity into its drawing.
- `probe-usecases/`: what the generated W-USECASE-UNREALISED reads (DS-596): a use case an operation realises, one
  realised only two specialisations down, a chain nothing realises, a cycle of two with one realised, a base nobody
  declares (expected), an operation realising a use case nobody declares. Its findings are coverage: `ds query
  <workspace> coverage` lists them.
- `probe-arity/`: each way a call's count is said, what the generated E-MSG-ARITY reads (DS-596, DS-1104): one parameter, many, none; a range when some
  have a default, below, inside and above it; a free function; a static method on its class; a member through a base;
  and an attribute named as if called, through a participant, on self and on the class (W-MSG-UNDECLARED, no calls).
- `probe-language/`: what the generated W-LANGUAGE-UNKNOWN reads (DS-596): a well-known name, a version after it, a
  misspelling, a name too short to be one, a name no language has, two at once, one said twice, a trailing comma, and
  boxes that hold their container's language, which are not judged.
- `probe-bind/`: what the generated E-DATACLASS-ABSTRACT and W-PARENT-IGNORED read, said while binding before (DS-596):
  a dataclass with an abstract method, one concrete, a class with an abstract method; a parent: field on a requirement,
  a verification and a constraint, a nested requirement; and a class and a requirement diagram over them, drawn with the
  steps a drawing selects.
- `probe-rules/`: what the generated W-RULE-NO-REQUIREMENT reads (DS-596): a rule that answers to a requirement, to a
  constraint, to both, to one nobody declares, and to nothing. Its finding is coverage: `ds query <workspace> coverage`.
- `probe-fields/`: a field no kind declares on every kind with a body (DS-596, DS-1106), what the generated W-FIELD-UNKNOWN
  reads, and a closed field with a value it does not take (W-FIELD-VALUE, hand-written beside it).
- `probe-op/`: what the generated W-OPERATION-NO-BEHAVIOUR reads (DS-1110): an operation with its default sequence, with
  only a scenario written apart (by its path or a scenario: field), with both, with nothing, and two overloads.
- `probe-neighbours/`: what the generated W-DIAGRAM-NEIGHBOURS reads (DS-1107): neighbours: within an int, with leading
  zeros, one past the bound, a word, a negative, a star and a fraction.
- `probe-cst/`: what the generated W-CST-NO-VERIFICATION reads (DS-1108): a constraint verified, checked by a rule of one
  holds or one never, governed by a rule of two claims or none or by a class writing holds:, a draft, and one with nothing.
- `gen_synth.py`: writes the large workspace of each run (3,200 classes, a sparse taxonomy, deterministic), so no
  copy of it is kept (DS-361's generator).
- `probe-interface-signature/`: what the generated W-INTERFACE-SIGNATURE reads (DS-958). The corpus had one finding, in
  audit. ds gives 6 here: a parameter's type, a return's type, a missing return, two templates of one argument
  (vector and set, which DS-1105's use-case check misses), and two through a base. Seven cases give
  none: a qualified and an unqualified name of one type, spaces inside a template, a parameter's default, two overloads
  of one name, the nearer of two declarations, an operation the class does not declare, and an interface nobody declares.
- The rule language since the generic model was parked (DS-1201), one probe per feature, each written so it fires
  once and stays silent once, so identity and DS-1201's compare of the rule engines read it. No workspace wrote any of
  them, so the compare said "same" without reading them:
  - `probe-range-kinds/`: a range over several kinds, `for function|method f`, in a rule and a table, and a kind
    written twice (DS-1143);
  - `probe-has-types/`: `has(x.types, v)` over a signature's, an attribute's and a template method's type names
    (DS-1142, DS-1193);
  - `probe-severity/`: a broken warning rule (W-RULE-BROKEN), a broken error rule and one with no severity
    (E-RULE-BROKEN), a warning rule that holds (DS-1146);
  - `probe-booleans/`: `true` and `false` as the words a field holds (DS-617);
  - `probe-artefact-names/`: an id in a rule is that artefact, after `=` too, and one nobody declares is told (DS-799);
  - `probe-table-columns/`: a column whose where finds nothing keeps its row, a where under a column filters the
    table, a where on a field's text, a yes/no column (DS-803, DS-940);
  - `probe-definition-scope/`: a definition out of a table's scope named by its bare name (told, with the identity
    that reaches it) and by that identity (read) (DS-1144).
- `probe-flipped-audit/`: tests/corpus/audit with every rule's claim flipped by `gen_flipped.py`, so its rules break
  (DS-1201). Kept: audit is small and stands still.
- `gen_flipped.py`: writes design with every rule's claim flipped, holds to never and never to holds, for each run
  (`generated/flipped-design`), so the gate reads the thousands of breaches design's own rules, which hold, never give
  (DS-1201). A frozen copy would drift from design; `tests/system/python/test_gen_flipped.py` checks with ds that every
  rule of design is flipped.
