# How we design

*Practices agreed with the Owner while cleaning up driftspec (2026-11-09). They are
ours: the way this project is built, not checks driftspec
ships for anybody. What is C++ design in general lives in the C++ guide of argos,
`GUIDE-cpp-design` (argos-implementation-cpp14): interfaces as a module's contract,
the naming of interfaces (`I<Name>`) and abstract classes (`A<Name>`), abstract
classes as a justified exception, a step that changes state or reads it, generic
pieces only where they save our own work, ownership at the boundary. This page
keeps what is particular to driftspec. Each practice says whether a rule in the
project's design already checks it, or what the rule language still lacks.*

## A fact lives in one place

What the language is (kinds, relations, containers, which fields are derived)
lives in the metamodel; how an identity is written lives in `model/Identity`.
Everything that needs the fact reads it from there. A list of kinds or relations
written by hand in a consumer is a copy, and copies drift: most defects of the
first cleanup wave were two copies of one fact that no longer agreed. A test
holds the metamodel to the grammar, so the two cannot drift apart again.

## Requirements, constraints, rules

What is asked from outside is a requirement (what the system is or has), a use
case (what happens) or a constraint (what always or never holds), as
`perspectives.md` says. How we build the system is not a requirement: a
principle of construction is a constraint of the project, and a rule in the
design makes it real: the rule carries `@constraint`, and an approved constraint
that nothing checks is `W-CST-NO-VERIFICATION`.

Bug fixes, optimizations and refactors add no requirement: they go to the
requirement that already owns the behaviour, with the regression test it should
have had.

## A refactor proves it changed nothing

A refactor keeps the output identical, and we show it: export, scene, check and
every diagram of every example and of driftspec's design, compared
byte for byte with `main`. A difference is a defect of the refactor until it is
explained. `tools/same.sh <ds-of-main> <ds-of-the-branch>` does the comparison
(`tools/identity.py`): every workspace of the repository, its probes and a large
generated one, every output of each, the manual and each command's help; CI's
`identity` job runs it on every merge request that changes what `ds` is built from.

## Draw before building

A change to the architecture is drawn first as a `.ds` proposal in the live
viewer, discussed there, and its principles written as rules over the proposal.
Code comes after the design is settled.

## Rules that already check these practices

They are rules of driftspec's own design. The checker holds its steps as `IStep`
and names none of the concrete ones (`checker-knows-steps-as-istep`), and no step
depends on another (`no-step-knows-another`), in `design/ds/check.ds`. A pure
interface is named `I` and a capital, a class with abstract and concrete members
`A` and a capital, and a family is reached through its interface
(`design/ds/conventions.ds`).
