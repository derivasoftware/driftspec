---
id: BOK-00006-1
type: guide
title: What ds writes is deterministic, byte for byte, so a difference between two outputs always means something
tags:
  - determinism
  - release
---

# What ds writes is deterministic, byte for byte, so a difference between two outputs always means something

What ds writes is what its users get: a report, an export, a scene, a drawing, a page of the manual. Its value as a
record depends on one property. The same design, read by the same ds, gives the same bytes. Then any difference between
two outputs comes from a difference in the design or in ds, never from how the run went.

## What must not change an output

- **The number of jobs.** `-jN` only changes how long a command takes. check, export, render and query write at any
  `-jN`, past the machine's threads too, exactly what they write at `-j1` (CST-00728-1).
- **The order things were found in.** The model hands its entities to every reader in the order of their identities,
  whatever order they were declared in and whatever lookup the model keeps (CST-00020-1). Exports, finding lists and
  queries inherit that order, and so do the relations, in the model's order (DS-349).
- **The run.** Two runs of the same ds on the same input give the same output. Two checkouts of one version are one
  version: places are said inside the workspace's folder (DS-1155).

## Why it matters

- A refactor can be shown to change nothing: its outputs equal main's.
- Two versions of a design can be compared, and only what changed in the design shows. `ds delta` and the
  revision-stale check rest on this (CST-01620-1): an approved artefact that changed under its revision is found by
  comparing what ds reads on each side.
- A finding, a witness or a drawing that moves without a cause is a defect, not noise.

## When this applies elsewhere

Anything that writes what a user reads or a machine compares: write it in an order that comes from the content
(identities, the model's order), never from the order of discovery or of a thread pool.
