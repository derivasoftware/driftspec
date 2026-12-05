// Where the lesson's card stands (DS-843): never on the line it points at. These tests run the page's own code, taken
// from playground/web/index.html as it ships.
import { describe, test } from 'vitest';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { join } from 'node:path';

const root = process.env.ROOT;
assert.ok(root, 'ROOT is set');
const page = readFileSync(join(root, 'playground/web/index.html'), 'utf8');
const from = page.indexOf('const PET_ROOM = ');
const to = page.indexOf('// where a write will land');
assert.ok(from > 0 && to > from, 'the page still has the part that places the card');
const { cardSpot, paneSpot } = new Function(`${page.slice(from, to)}\nreturn { cardSpot, paneSpot };`)();

const box = { left: 215, right: 705, top: 76, bottom: 715 }; // the editor at 1440 by 900
const [w, h] = [320, 165];
const at = (n: number) => ({ left: 263, top: 80 + 20 * (n - 1), bottom: 100 + 20 * (n - 1) });
const covers = (spot: any, line: any) => spot.y - 34 < line.bottom && spot.y + h > line.top;

describe('the card of a lesson', () => {
  test('stands beside the text when there is room', () => {
    assert.deepEqual(cardSpot(at(5), 340, at(9).bottom, box, w, h), { x: 380, y: at(5).top - 8 });
  });

  test('stands below a short file with a long line, on none of its lines', () => {
    for (let n = 1; n <= 9; n++) {
      const spot = cardSpot(at(n), 520, at(9).bottom, box, w, h);
      for (let k = 1; k <= 9; k++) assert.ok(!covers(spot, at(k)), `line ${n}: the card covers line ${k}`);
      assert.ok(spot.x >= box.left && spot.x + w <= box.right && spot.y + h <= box.bottom);
    }
  });

  test('for a drawing, stands below the drawings and off the code', () => {
    const right = { left: 710, right: 1440, top: 50, bottom: 688 };
    const pane = { left: 721, right: 1429, top: 62, bottom: 360 };
    const spot = paneSpot(pane, 360, right, w, 220);
    assert.ok(spot.x >= right.left && spot.x + w <= right.right && spot.y - 34 >= 360 && spot.y + 220 <= right.bottom);
  });

  test('for a drawing with no room below, stands beside it', () => {
    const right = { left: 710, right: 1440, top: 50, bottom: 688 };
    assert.deepEqual(paneSpot({ left: 721, right: 1429, top: 62, bottom: 600 }, 600, right, w, 220),
      { x: 721 - w - 14, y: 102, alt: { x: 737, y: 110 } });
  });

  test('in a long file, stands off the line it points at', () => {
    for (let n = 1; n <= 20; n++) assert.ok(!covers(cardSpot(at(n), 700, at(60).bottom, box, w, h), at(n)), `line ${n}`);
  });
});
