# The identity gate's own inputs (DS-577, B6)

What `tools/identity.py` compares beyond the repository's workspaces:

- `probe-escapes/`, `probe-invalid-utf8/`: DS-396's probes of JSON fidelity, a title with every character JSON
  escapes and a file that is not UTF-8. They are written byte by byte on purpose: pre-commit leaves this folder alone.
- `probe-rule-claims/`: the rules and definitions the generated checks of rules read (DS-596, DS-1087): a rule with no
  claim, two, one that holds and one that never, one claim whose text has a `;` in it (one claim to ds, DS-1088), a
  definition with no case and one with a case. The corpus had none, so the identity gate compared nothing for them.
- `gen_synth.py`: writes the large workspace of each run (3,200 classes, a sparse taxonomy, deterministic), so no
  copy of it is kept (DS-361's generator).
