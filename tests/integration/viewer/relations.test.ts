// The relations the viewer's map draws at rest (DS-504): inheritance alone unless the reader turns a kind on, from a
// list of every kind, the choice kept. These tests run the part of the viewer that decides it, taken from
// viewer/scene.html as it ships. Run by vitest, as tours.test.ts: ROOT is the source tree. driftcore runs these same four
// (DS-1097); they stay here while VER-00385-1 names them, until the Owner takes VER-00385-2, the end-to-end test below,
// in its place. DS is the ds binary, for that one.
import { describe, test } from 'vitest';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
import { join } from 'node:path';
import { inflateSync } from 'node:zlib';

const ROOT = process.env.ROOT;
assert.ok(ROOT, 'ROOT is set');
const VIEWER = process.env.VIEWER;  // driftcore's scene.html (DS-1072)
assert.ok(VIEWER, 'VIEWER is set');
const page = readFileSync(VIEWER, 'utf8');
const from = page.indexOf('// ---- relations at rest, decided (');
const to = page.indexOf('// ---- relations at rest, decided: end ----');
assert.ok(from >= 0 && to > from, 'the viewer marks the part that decides the relations at rest');
const decided = new Function(`${page.slice(from, to)}\nreturn { REL_KINDS, relationsOn, restKindOf };`)() as {
  REL_KINDS: string[];
  relationsOn: (saved: string | null) => Record<string, boolean>;
  restKindOf: (kind: string, perspective: string, inOneBox: boolean) => string;
};
const on = (saved: string | null): string[] => Object.entries(decided.relationsOn(saved)).filter(([, v]) => v).map(([k]) => k);

describe('the relations the map draws at rest', () => {
  test('inheritance alone until the reader turns a kind on', () => {
    assert.deepEqual(on(null), ['inherits', 'realises']);
    assert.deepEqual(on('not json'), ['inherits', 'realises'], 'a choice that cannot be read is no choice');
    assert.deepEqual(on('{"calls":true}'), ['inherits', 'realises'], 'nor one that is not a list of kinds');
  });

  test('a choice is kept as the list of the kinds on, inheritance included', () => {
    assert.deepEqual(on('["calls","depends"]'), ['depends', 'calls']);
    assert.deepEqual(on('[]'), [], 'inheritance turned off stays off');
    assert.deepEqual(on('["inherits","nonsense"]'), ['inherits'], 'a name that is no kind is left out');
  });

  test('every relation the map can draw is in the list, each drawn in a style of its own', () => {
    assert.deepEqual(decided.REL_KINDS, ['inherits', 'realises', 'depends', 'owns', 'shares', 'refs', 'uses', 'calls', 'consumes', 'breaks']);
    const style = /const STYLE=\{([\s\S]*?)\};\n/.exec(page);
    assert.ok(style, 'the viewer writes a style per kind');
    for (const k of decided.REL_KINDS) assert.match(style[1], new RegExp(`(^|[,{\\s])${k}:\\{`), `${k} has its stroke`);
  });

  test('across two boxes in structure a relation is drawn as their dependency, unless it inherits; elsewhere as itself', () => {
    assert.equal(decided.restKindOf('calls', 'structure', false), 'depends');
    assert.equal(decided.restKindOf('owns', 'structure', false), 'depends');
    assert.equal(decided.restKindOf('inherits', 'structure', false), 'inherits');
    assert.equal(decided.restKindOf('realises', 'structure', false), 'realises');
    assert.equal(decided.restKindOf('owns', 'structure', true), 'owns');
    assert.equal(decided.restKindOf('calls', 'behaviour', false), 'calls');
    assert.equal(decided.restKindOf('breaks', 'logic', false), 'breaks');
  });
});

const DS = process.env.DS;

describe('the relations the map draws at rest, on the page ds writes', () => {
  test('the page draws inheritance alone until the reader turns a kind on, from a list of every kind', () => {
    const html = execFileSync(DS as string, ['render', join(ROOT, 'examples', 'hola'), '-f', 'html'], { maxBuffer: 1 << 28 }).toString();
    const packed = /const VIEWER='([^']*)'/.exec(html);
    assert.ok(packed, "the page packs the viewer's code");
    const viewer = inflateSync(Buffer.from(packed[1], 'base64')).toString();
    const from = viewer.indexOf('// ---- relations at rest, decided (');
    const to = viewer.indexOf('// ---- relations at rest, decided: end ----');
    assert.ok(from >= 0 && to > from, 'the page carries the part that decides the relations at rest');
    const decided = new Function(`${viewer.slice(from, to)}\nreturn { REL_KINDS, relationsOn };`)() as {
      REL_KINDS: string[];
      relationsOn: (saved: string | null) => Record<string, boolean>;
    };
    const on = Object.entries(decided.relationsOn(null)).filter(([, v]) => v).map(([k]) => k);
    assert.deepEqual(on, ['inherits', 'realises']);
    assert.deepEqual(decided.REL_KINDS, ['inherits', 'realises', 'depends', 'owns', 'shares', 'refs', 'uses', 'calls', 'consumes', 'breaks']);
  });
});
