---
id: BOK-00002-1
type: guide
title: Every command executes within its budget of instructions
tags:
  - performance
---

# Every command executes within its budget of instructions

DriftSpec is asked many times for each change a person makes. An editor
preview redraws the diagram on every save, the language server checks the
workspace as the text changes, and an agent loop runs a check after each edit
it makes. Each of those callers waits for the answer before doing anything
else.

So each of ds's commands has a budget on a workspace of a hundred classes with
their relations, behaviours and diagrams, counted in the user-space
instructions it executes in a Release build (CST-00001-3): 50 million to check,
65 million to export, 185 million to draw a class diagram, 50 million to draw a
sequence diagram, 125 million to draw the whole model, and 55 million to load
the workspace through the Python API and draw one diagram.

## Where the numbers come from

A tenth of a second is the usual threshold below which a response reads as
immediate: the person sees cause and effect, not a wait. Above it, a preview
lags behind the typing and a person starts batching changes to avoid the
pause, which is the opposite of what a live design is for. For an agent the
cost is plainer: a loop of a few hundred checks at one second each is minutes
of nothing.

The budgets were first written as that tenth of a second. They are now half
again what each command executed when they were set, and on a development
machine every one of them takes well under a hundred milliseconds. The
hundred classes are a realistic size for one component's design, larger than
most, and the size the tool's own design is measured against.

## Why instructions and not milliseconds

A time asks the machine as much as the product. The same hundred classes drew
in 27 ms on an idle machine and in 156 ms on the same machine with every core
busy, while the instructions executed did not move: 144,321,937 to 144,322,013
over twenty runs (DDEV-1655). A budget in milliseconds fails on a busy CI
runner and passes on a fast laptop without the product changing; a budget in
instructions moves only when the product does.

The tests count with prueba's instruction counter. Where a machine or a build
cannot count (no counter, another operating system, a build that is not
Release), the test runs the command and skips, saying why. It never falls back
to the clock; the clock only guards against a command that hangs.

## Why it is a budget and not a measurement

Speed does not stay by itself. Each new check, export or drawing adds a
little, none of them is slow alone, and a tool that has no number to stay
under drifts past it without anyone deciding so.

A stated budget turns that drift into a decision. A change that would cross it
is either made faster or argued for, in the open.

## Why it binds every command

A budget on one command would let the cost move elsewhere: a fast check and a
slow drawing give a preview that lags all the same. So the budget applies to
loading, checking, exporting, querying and drawing alike. Because it applies to
everything the tool does rather than to one capability, it is a constraint and
not a requirement.

## Whose budget it is

These budgets are ds's, on ds's commands. Code another tool writes for ds is
held to them where it runs: the checks driftdomain generates execute inside
ds check, and REQ-01656-1 counts them there, under CST-00001-3. driftdomain's
own commands (dd check, dd read, the generators) are not ds commands and are
not under this budget; what they cost has its own requirements in
driftdomain.

## What it rules out

- A background service or cache that the tool needs in order to be fast. If
  a cold run is within the budget, nothing has to be kept warm, and nothing
  warm can go stale.
- Work that grows faster than the workspace. A check that compares every
  entity with every other is fine at ten classes and fails the budget at a
  hundred.
