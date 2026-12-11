// The trunk the viewer's map joins a class to a base above it with (DS-1090): up from the class, across, up into the
// base, unless that runs through a box in between; then the line goes round the boxes as every other line does. These
// tests run the part of the viewer that decides it, taken from driftcore's scene.html as it ships, over hand-placed
// boxes and over the scene ds writes for its own design. Run by vitest, as tours.test.ts: DS is the ds binary, VIEWER
// driftcore's page, ROOT the source tree.
import { describe, test } from 'vitest';
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { join } from 'node:path';

const env = (name: string): string => {
  const value = process.env[name];
  assert.ok(value, `${name} is set`);
  return value;
};
const DS = env('DS');
const ROOT = env('ROOT');
const page = readFileSync(env('VIEWER'), 'utf8');
const part = (name: string): string => {
  const from = page.indexOf(`// ---- ${name} (`);
  const to = page.indexOf(`// ---- ${name}: end ----`);
  assert.ok(from >= 0 && to > from, `the viewer marks the part: ${name}`);
  return page.slice(from, to);
};
type Box = { id: string; parent: string; kind: string; x: number; y: number; w: number; h: number };
type Point = [number, number];
const trunkPath = new Function(`${part('a trunk, decided')}\nreturn trunkPath;`)() as (a: Box, b: Box, boxes: Box[]) => Point[] | null;
// the viewer is plain JavaScript: its scene is read untyped
type Scene = any;
const decode = new Function(`${part('the scene, decoded')}\nreturn decode;`)() as (raw: unknown) => Scene;

const at = (id: string, x: number, y: number, w: number, h: number): Box => ({ id, parent: '', kind: 'unit', x, y, w, h });
// a segment strictly through a box: along its inside, not on its border
const through = (o: Box, [ax, ay]: Point, [bx, by]: Point): boolean =>
  ax === bx
    ? o.x < ax && ax < o.x + o.w && Math.min(ay, by) < o.y + o.h && o.y < Math.max(ay, by)
    : o.y < ay && ay < o.y + o.h && Math.min(ax, bx) < o.x + o.w && o.x < Math.max(ax, bx);
const crosses = (path: Point[], boxes: Box[]): Box[] => boxes.filter((o) => path.some((p, i) => i > 0 && through(o, path[i - 1], p)));

describe('the trunk from a class to a base above it', () => {
  test('with nothing between them, the line is the trunk: up, across at most half the gap, up into the base', () => {
    const base = at('base', 0, 0, 100, 40), child = at('child', 200, 200, 100, 40);
    assert.deepEqual(trunkPath(child, base, []), [[250, 200], [250, 62], [50, 62], [50, 40]]);
  });

  test('a box in its way, on any of its three legs, leaves no trunk: the line is routed round the boxes', () => {
    const base = at('base', 0, 0, 100, 40), child = at('child', 200, 200, 100, 40);
    assert.equal(trunkPath(child, base, [at('below the child', 220, 100, 60, 40)]), null, 'on the leg up from the class');
    assert.equal(trunkPath(child, base, [at('in the corridor', 120, 50, 40, 30)]), null, 'on the leg across');
    assert.equal(trunkPath(child, base, [at('under the base', 20, 45, 60, 10)]), null, 'on the leg into the base');
  });

  test('a box beside the trunk, or one it only touches, leaves it a trunk', () => {
    const base = at('base', 0, 0, 100, 40), child = at('child', 200, 200, 100, 40);
    assert.ok(trunkPath(child, base, [at('beside', 300, 80, 60, 40)]));
    assert.ok(trunkPath(child, base, [at('touching', 250, 100, 60, 40)]), 'its border on the leg');
  });

  test("on ds's own design, every trunk the map draws between classes passes no box, and some lines once trunks are routed", () => {
    const scene = decode(JSON.parse(execFileSync(DS, ['render', join(ROOT, 'design'), '-f', 'json'], { maxBuffer: 1 << 28 }).toString()));
    const byId = new Map<string, Box>();
    for (const n of scene.nodes) {
      const [x, y, w, h] = n.full;
      byId.set(n.id, { id: n.id, parent: n.parent || '', kind: n.kind, x, y, w, h });
    }
    const chain = (id: string): string[] => {
      const out: string[] = [];
      for (let n = byId.get(id); n; n = byId.get(n.parent)) out.push(n.id);
      return out;
    };
    const boxes = [...byId.values()].filter((b) => ['package', 'module', 'interface', 'unit'].includes(b.kind));
    // what a line may not run through, as the viewer's routes take it: the boxes outside both ends' chains that sit
    // at the top or inside one of those chains
    const obstacles = (a: Box, b: Box): Box[] => {
      const c = new Set([...chain(a.id), ...chain(b.id)]);
      return boxes.filter((o) => !c.has(o.id) && (!o.parent || c.has(o.parent)));
    };
    let trunks = 0, routed = 0;
    for (const l of scene.links) {
      if (l.kind !== 'inherits' && l.kind !== 'realises') continue;
      const a = byId.get(l.from), b = byId.get(l.to);
      if (!a || !b || a.kind !== 'unit' || b.kind !== 'unit' || a === b || b.y + b.h > a.y - 4) continue;
      const path = trunkPath(a, b, obstacles(a, b));
      if (!path) { routed++; continue; }
      trunks++;
      const c = new Set([...chain(a.id), ...chain(b.id)]);
      assert.deepEqual(crosses(path, boxes.filter((o) => !c.has(o.id))).map((o) => o.id), [], `${a.id} -> ${b.id} passes no box`);
    }
    assert.ok(trunks > 0, 'some lines are trunks');
    assert.ok(routed > 0, 'and some, that a trunk would draw through boxes, go round them');
  });
});
