// The relations the viewer's map draws at rest (DS-504), on the page ds writes: driftcore's viewer decides them, and
// driftcore tests that part of it (its tests/integration/viewer/relations.test.ts, DS-1097); here, end to end, the page
// ds render writes carries that part and it draws inheritance alone until the reader turns a kind on. Run by vitest,
// as tours.test.ts: DS is the ds binary, ROOT the source tree.
import { describe, test } from 'vitest';
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { join } from 'node:path';
import { inflateSync } from 'node:zlib';

const env = (name: string): string => {
  const value = process.env[name];
  assert.ok(value, `${name} is set`);
  return value;
};
const DS = env('DS');
const ROOT = env('ROOT');

describe('the relations the map draws at rest, on the page ds writes', () => {
  test('the page draws inheritance alone until the reader turns a kind on, from a list of every kind', () => {
    const html = execFileSync(DS, ['render', join(ROOT, 'examples', 'hola'), '-f', 'html'], { maxBuffer: 1 << 28 }).toString();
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
