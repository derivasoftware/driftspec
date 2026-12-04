// The live page's list of findings opens by itself at the first error (DS-874, NEW-25). These tests run the page's own
// code, taken from python/driftspec/live_page.py as it ships.
import { describe, test } from 'vitest';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { join } from 'node:path';

const root = process.env.ROOT;
assert.ok(root, 'ROOT is set');
const page = readFileSync(join(root, 'python/driftspec/live_page.py'), 'utf8');
const from = page.indexOf('function followErrors(');
const to = page.indexOf('function perspective(');
assert.ok(from > 0 && to > from, 'the page still has the part that opens the list');
const followErrors = new Function(`${page.slice(from, to)}\nreturn followErrors;`)();

// the list's box and its lines, as the page has them: `fails` marks a line whose finding fails the check
function aList(lines: string[]) {
  const shown: string[] = [];
  const items = lines.map((cls) => ({ cls, scrollIntoView: () => shown.push(cls) }));
  return {
    box: { open: false },
    list: { querySelector: (sel: string) => (sel === 'li.fails' ? items.find((i) => i.cls === 'fails') ?? null : null) },
    shown,
  };
}

describe('the list of findings on the live page', () => {
  test('opens when errors appear where there were none, at the first error', () => {
    const { box, list, shown } = aList(['warn', 'fails', 'fails']);
    assert.equal(followErrors(0, 2, box, list), true);
    assert.equal(box.open, true);
    assert.deepEqual(shown, ['fails']);
  });

  test('stays as the reader left it while the errors stay, or when there are none', () => {
    for (const [was, now] of [[2, 2], [1, 3], [3, 0], [0, 0]]) {
      const { box, list, shown } = aList(['fails']);
      assert.equal(followErrors(was, now, box, list), false, `${was} -> ${now}`);
      assert.equal(box.open, false);
      assert.deepEqual(shown, []);
    }
  });
});
