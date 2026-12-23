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
`src/ds/check/ArtefactChecks.cpp`), from the driftspec domain (DS-965), and the checks of definitions
and rules (`include/drift/ds/check/RuleChecks.hpp`, `src/ds/check/RuleChecks.cpp`, DS-1087, DS-1088), and the
depth a diagram asks for (`include/drift/ds/check/DiagramChecks.hpp`, `src/ds/check/DiagramChecks.cpp`, DS-596), and
walkthroughs and steps that say nothing (`include/drift/ds/check/WalkthroughChecks.hpp`,
`src/ds/check/WalkthroughChecks.cpp`, DS-596, DS-1096), and the cycles of refines and inherits (in ArtefactChecks
for requirements and use cases, `include/drift/ds/check/StructureChecks.hpp`, `src/ds/check/StructureChecks.cpp`
for classes, DS-596), and the use cases nothing realises (`include/drift/ds/check/UseCaseChecks.hpp`,
`src/ds/check/UseCaseChecks.cpp`, DS-596), and the language a box writes (`include/drift/ds/check/LanguageChecks.hpp`,
`src/ds/check/LanguageChecks.cpp`, DS-596, judged in Derivation before the fill-down), and the count a call passes
(`include/drift/ds/check/BehaviourChecks.hpp`, `src/ds/check/BehaviourChecks.cpp`, DS-596, run at the end of BehaviourTyping), and the fields a kind does not declare
(`include/drift/ds/check/FieldChecks.hpp`, `src/ds/check/FieldChecks.cpp`, DS-596, generated with `--only all` over
every module's kinds, DS-1106, run in StructureCheck), and the values a closed field does not take
(`include/drift/ds/check/FieldValueChecks.hpp`, `src/ds/check/FieldValueChecks.cpp`, W-FIELD-VALUE, DS-1109). The
catalogue of finding codes is generated too (`include/drift/ds/model/Code.hpp`, `src/ds/model/Codes.cpp`, DS-1183):
the domain declares every diagnostic, with its code, severity, meaning, fix and note, in `common/code.dd`, so one is
added there, once, and generated here. What dd finds of them is written as cases, `diagnostic CODE { ... }`, beside the
kind each is about (DS-1379).

The domain is ds's own (DS-1190): `domains/driftspec/` (its `.dd` files) and `mappings/driftspec.json` (the orders
the domain does not say: the Kind identities, some kinds' parents), in this repository. driftdomain is its generator,
at the revision the files name. The domain's marks (the relations it marks derived, the kinds whose children are
ordered) are generated too, in `tests/fixtures/domain/marks.txt`, and `tests/system/python/test_marks_parity.py`
holds ds's exported metamodel to them.

Each generated class runs inside a
step of the check, its host, and says in `needs()` the steps that make what it reads: the host must bring them
(`TestGeneratedHosts`). `tools/regenerate.py` lists each generation with its module, class and codes. The file is
checked in, so a build of ds needs neither the generator nor the domain.

## What its first lines say

Three things, enough to make it again:

- the generator, with its version: `driftdomain 0.1.4 (python -m driftdomain.ir.dsgenerator)`;
- the domain: `from domains/driftspec`;
- the generator's revision: `at 20d302d`, the driftdomain commit that generated it from the domain in this
  repository.

The version is what the file is checked by, and the revision a second check: the driftdomain installed to make it
again must be that version, built from that revision.

And one instruction: `Do not edit: regenerate.`

## How it changes

A change to what such a file does goes to the domain, `domains/driftspec/` here, in the same merge request that
generates the files again, with ds's `.clang-format`: the change to them is the generator's output alone.
A change that also needs a new generator goes in three steps: the generator in a driftdomain merge request first;
then the ds merge request that edits the domain and generates at that driftdomain; then driftdomain's tests move
their pin of ds's domain to that ds commit.

The two repositories pin each other, and neither is a build dependency of the other. ds names the driftdomain
revision that generates its files (their headers); driftdomain's tests read ds's domain at a ds commit they name
(a full sha, moved by hand in a driftdomain merge request). ds's `regenerate` job is the authority on whether ds's
domain generates. A hand edit would be lost at the next generation, and nobody could tell the domain and the code
apart any more.

The command, with driftdomain installed (its wheel, or a checkout with `pip install -e`) at the version to name,
from ds's root: `tools/regenerate.py --write`, then `tools/regenerate.py` to check. One generation by hand:

```bash
driftdomain read domains/driftspec > driftspec.ir.json
python -m driftdomain.ir.dsgenerator driftspec.ir.json --only artefacts \
  --class ArtefactChecks --codes W-REQ-NO-VERIFICATION,W-CST-NO-VERIFICATION --out <driftspec> \
  --source domains/driftspec --revision <its BUILD_INFO commit, 7 hex> --mapping mappings/driftspec.json \
  --clang-format <clang-format 20> --style-file <driftspec>/.clang-format
```

What it writes must give the outputs ds gave before, byte for byte (BOK-00006-1), unless the change says which
outputs it means to change.

## How it is checked

`tools/regenerate.py` makes the files again with the driftdomain installed in its Python, after checking it is the
version and the revision they name, and fails when any byte differs. It runs as the test
`TestGeneratedFiles.EachGeneratedFileIsWhatItsRevisionGeneratesByteForByte` (with `CLANG_FORMAT` a clang-format 20),
and is skipped when no driftdomain is installed. CI's `regenerate` job installs driftdomain at the revision the files
name (from source through FLEET_GIT until driftdomain is in the registry) and runs it on every merge request that
changes the domain, the mapping, the files or the check.
