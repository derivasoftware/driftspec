---
id: BOK-00009-1
type: guide
title: A generated file says where it comes from and is changed only by generating it again
tags:
  - generated-code
  - driftdomain
---

# A generated file says where it comes from and is changed only by generating it again

Some of ds's code is written by a generator from a domain: today the artefact kinds
(`src/ds/model/MetamodelArtefacts.cpp`) and their checks (`include/drift/ds/check/ArtefactChecks.hpp`,
`src/ds/check/ArtefactChecks.cpp`), from the driftspec domain in driftdomain (DS-965). The file is
checked in, so a build of ds needs neither the generator nor the domain.

## What its first lines say

Three things, enough to make it again:

- the generator, with its version: `driftdomain 0.1.4 (python -m driftdomain.ir.dsgenerator)`;
- the domain: `from domains/driftspec`;
- the domain's revision: `at 078c1df`, the driftdomain commit it was read from.

And one instruction: `Do not edit: regenerate.`

## How it changes

A change to what such a file does goes to the domain, in driftdomain, first. Then the file is generated
again from the new revision, with ds's `.clang-format`, and the change to it is the generator's output
alone. A hand edit would be lost at the next generation, and nobody could tell the domain and the code
apart any more.

The command, run from a driftdomain checkout at the revision named:

```bash
build/dd read domains/driftspec > driftspec.ir.json
PYTHONPATH=src python -m driftdomain.ir.dsgenerator driftspec.ir.json --only artefacts \
  --class ArtefactChecks --codes W-REQ-NO-VERIFICATION,W-VER-NO-TEST --out <driftspec> \
  --source domains/driftspec --revision <commit> --clang-format <clang-format 20> \
  --style-file <driftspec>/.clang-format
```

What it writes must give the outputs ds gave before, byte for byte (BOK-00006-1, the identity gate),
unless the change says which outputs it means to change.
