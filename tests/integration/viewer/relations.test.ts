// The relations the viewer's map draws at rest (DS-504), on the page ds writes: inheritance alone unless the reader
// turns a kind on, from a list of every kind; which kinds start on is the draw the core's layer gives each kind in the
// scene's looks (DS-1337). The viewer's own tests of that part live in driftcore with the viewer
// (DS-1097); this one runs ds render and reads the part from the page it writes, packed as the page ships it. Run by
// vitest, as tours.test.ts: ROOT is the source tree, DS the ds binary.
import { describe, test } from 'vitest';
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { join } from 'node:path';
import { inflateSync } from 'node:zlib';

const ROOT = process.env.ROOT;
assert.ok(ROOT, 'ROOT is set');

const DS = process.env.DS;

describe('the relations the map draws at rest, on the page ds writes', () => {
  // @verifies VER-00385-2
  test('the page draws inheritance alone until the reader turns a kind on, from a list of every kind', () => {
    const html = execFileSync(DS as string, ['render', join(ROOT, 'examples', 'hola'), '-f', 'html'], { maxBuffer: 1 << 28 }).toString();
    const packed = /const VIEWER='([^']*)'/.exec(html);
    assert.ok(packed, "the page packs the viewer's code");
    const viewer = inflateSync(Buffer.from(packed[1], 'base64')).toString();
    // the page ships the code without its comments: the part goes from its list of kinds to what the reader keeps on
    const from = viewer.indexOf('const REL_KINDS=');
    const to = viewer.indexOf('const REL_ON=');
    assert.ok(from >= 0 && to > from, 'the page carries the part that decides the relations at rest');
    const decided = new Function(`${viewer.slice(from, to)}\nreturn { REL_KINDS, relationsOn };`)() as {
      REL_KINDS: string[];
      relationsOn: (saved: string | null, atRest: (kind: string) => boolean) => Record<string, boolean>;
    };
    // the kinds the scene's looks draw at rest by default: draw arrow, set by the core's layer or ds's
    const scene = JSON.parse(execFileSync(DS as string, ['render', join(ROOT, 'examples', 'hola'), '-f', 'json'], { maxBuffer: 1 << 28 }).toString());
    const looks = scene.looks as { kinds: Record<string, number>; sets: [string, string, number, number][][]; rules: [string, string, number, string][] };
    const atRest = (kind: string) =>
      (looks.sets[looks.kinds[kind]] || []).some(([p, v, r]) => p === 'draw' && v === 'arrow' && ['core', 'tool'].includes(looks.rules[r][0]));
    const on = Object.entries(decided.relationsOn(null, atRest)).filter(([, v]) => v).map(([k]) => k);
    assert.deepEqual(on, ['inherits', 'realises']);
    assert.deepEqual(decided.REL_KINDS, ['inherits', 'realises', 'depends', 'owns', 'shares', 'refs', 'uses', 'calls', 'consumes', 'breaks']);
  });
});
