---
id: BOK-00003-1
type: guide
title: The engine answers with read-only views into its model; a reader copies what it keeps
tags:
  - model
  - index
  - api
---

# The engine answers with read-only views into its model; a reader copies what it keeps

The engine keeps one model of the workspace: entities, the relations between
them, and an index for finding relations fast. Many readers ask it questions,
inside the engine (the checks, the drawings, the exports) and outside
it (the command line, the Python package, the WebAssembly build, the language
server). The model knows none of them.

This guide used to say the engine answers only with copies. The Owner decided
otherwise on 2026-12-01 (DS-735): copies are not required. Most readers only
read, and a copy made for every answer was a fifth of a large check's work.

## What a view is, and what it may do

A view is a reference, a pointer or a visit into something the model owns. The
engine hands out only **read-only** views. A reader can read through a view and
can never change the model with it, so the model says only what was declared.

## How long a view is good (CST-00030-1)

A view breaks when what it points at moves. The rule is one, for every reader:

- **A reader of a loaded workspace:** a view stays valid, and says the same,
  until that workspace is next loaded or reloaded. Questions, drawings and
  exports change nothing, so they leave every view good.
- **Inside a check:** the model is still being made (the linker relates, a
  derivation declares). A view handed to a walk (`Index::visitAll`,
  `visitOfKind`) is valid while the walk lasts, and the walk changes nothing in
  the model.

## What a reader that keeps or changes does

A reader that keeps something beyond a view's life, or wants to change it, makes
its own copy, and the copy is the reader's. The index still answers with copies
where a reader asks for a list it will keep (`Index::from`, `to`, `all`). The
choice is the reader's, made where the reader knows what it needs.

## Why one contract and no exception

It is tempting to give some readers more and others less. That makes the rule
depend on who is asking, and the model cannot know who is asking. A rule with
exceptions has to be checked case by case, and the case nobody checked is the
one that breaks. So every reader gets the same contract: the relations are read
only through the index, what the index hands out is read-only, and its life is
the one above.

## Why the order is the model's

The index answers in the order the model states the relations. Drawings and
exports are written from those answers, so an answer in any other order would
change the text they produce, and a diff of two exports would show changes
nobody made. One order, the model's, keeps every output reproducible.

## Why the index holds nothing of its own

The index is a way into the model, not a second model. It holds no fact the
model does not hold, and it changes in the same step as the model: declaring,
relating and renaming update both together. An index built apart from the
model, or refreshed later, would be stale for part of a check, and a check
that reads a stale index reports findings about a model that no longer
exists. Without the index the model gives the same answers, only slower.

## At the engine's edge

A caller outside the engine (the Python package, the WebAssembly build, the
command line) still gets a document the engine writes, not a view (CST-00009-1):
a view would outlive a reload the caller cannot see.

## One thread at a time (CST-00732-1)

A question that only reads can still change what the index keeps: it may sort a
list of names or build the tree. Nothing there holds a lock, so one thread at a
time asks a model.

Every thread driftspec starts, as of 2026-12-02 (DS-764):

- **The command line** runs all its work on one worker thread with a large stack.
- **`-jN`** parses files on several threads. Each gives back parsed files; none
  sees the model, which one thread makes afterwards.
- **The live viewer** has a thread that watches the files and one per request of
  a page. Only a reload asks a model, the one it has just made. Requests read
  the page and the report kept from it.
- **The language server** does all its work on one event loop, in one thread.
- **The Python package** enforces it (DS-773). A `Workspace` lets in one thread
  at a time; the others wait, without holding Python's lock (the GIL).

Two ways to hang remain, both rare:

- **Two workspaces that wait for each other.** Two threads are each inside a
  different `Workspace`, and in each a finalizer asks the other one.
- **A fork.** A process is forked while another thread is inside a `Workspace`:
  in the child that `Workspace` may stay locked.
