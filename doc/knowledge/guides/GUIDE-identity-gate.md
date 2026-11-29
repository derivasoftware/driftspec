---
id: BOK-00006-1
type: guide
title: A change says which outputs it changes, and the identity gate holds it to exactly those
tags:
  - identity
  - release
---

# A change says which outputs it changes, and the identity gate holds it to exactly those

What ds writes is what its users get: a report, an export, a scene, a drawing, a page of the
manual. A refactor keeps every byte of it (doc/design-practices.md), and a change that means to
change something says what. The identity gate holds both.

## What it compares

`tools/identity.py` (which `tools/same.sh` runs) runs two builds of ds with the same arguments and
compares stdout, stderr, the exit code and every file a command writes, byte for byte, nothing
normalised:

- every workspace of the repository: the design, `doc/proposals`, the examples, the playground's
  design, home page and lessons, each corpus of `tests/corpus`;
- DS-396's probes of JSON fidelity in `tests/identity/`, kept byte for byte, out of pre-commit's
  reach;
- a 3,200-class workspace `tests/identity/gen_synth.py` writes for each run, deterministic, so no
  copy of it is kept; its outputs are labelled `generated/sparse-3200`;
- for each: check, export, every question of query, the viewer's variants, every diagram in every
  format; then the manual, `--version` and each command's `--help`.

Locally: `tools/same.sh <ds-of-main> <ds-of-the-branch>`. In CI, the `identity` job builds main's
ds at the merge request's base (ccache serves its objects from main's builds) and compares it with
the merge request's, on every merge request that changes what ds is built from.

## Declaring a change

A merge request that changes an output on purpose declares it in `changelog.d/<KEY>.identity`,
beside its changelog entry: one line per output, its label as the gate prints it, then `  # ` and
why.

    manual limits  # the limits page is 0.3's, not 0.2's
    manual limits --json  # the same page, as JSON

The gate passes only when the outputs that differ are exactly the declared ones. An output that
differs undeclared fails it, and the gate prints the line to start from; an output declared that
does not differ fails it too. The job reads the declarations the merge request adds or changes,
and `tools/changelog.py` deletes one with its entry at the release.

## Why equality, not a waiver

A waiver says "let this through" and lets through whatever else changed with it. A declaration
says what changes, and equality makes it true: a reviewer reads the list and the reasons, and
nothing else can change unseen. A declaration that no longer differs fails as well, so the list
never says more than the change does.

## What it leaves out

Inputs that are another repository's stay out of this public one: the local gate also read a copy
of flota's design, and the CI gate does not. Its drawings are covered by driftspec's own design,
which is larger and is DriftSpec's.
