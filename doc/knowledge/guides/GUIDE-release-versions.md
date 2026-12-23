---
id: BOK-00008-1
type: guide
title: A release names one version everywhere, and is refused when it does not
tags:
  - release
  - version
---

# A release names one version everywhere, and is refused when it does not

DriftSpec's version lives in two files a merge request bumps together: the grammar's manifest,
`grammar/tree-sitter.json`, which is the version of the whole tool and the one `ds --version` says,
and `pyproject.toml`, which the Python build reads. The package that release-assets builds carries
the version again in its file names: the sdist `driftspec-X.Y.Z.tar.gz` and the wheel
`driftspec-X.Y.Z-….whl`.

## Why it is checked, not trusted

The places are written by hand, by a merge request, and read by different tools. Nothing makes
them agree. In the first dry run of the 0.3 release only the manifest was bumped: the job made a
0.2.42 sdist and filed it as 0.3.0, with checksums that looked right. A package that says one
version and holds another is worse than no package, because whoever installs it trusts the name.

## The rule

Before release-assets computes checksums, `tools/release_versions.py` reads the version from each
place and refuses the release when any place names none, names several, or names another version
than the rest. The message names each place and what it said, so the fix is plain: bump the file
that was left behind.

## What it leaves out

It does not decide the version: the version-bump job asks for the patch step, and a minor or major one
is decided at a release. It does not compare against the registry; an upload of a version already there is
refused by the registry itself.
