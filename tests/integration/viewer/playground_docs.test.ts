// The playground's Docs tab opened from its own address (DS-804): the page paints the tab of the address before its
// engine has started, so painting it waits for the engine. These tests run the page's own code, taken from
// playground/web as it ships, with an engine that starts when the test says.
import { describe, test } from 'vitest';
import assert from 'node:assert/strict';
import { mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { pathToFileURL } from 'node:url';

const root = process.env.ROOT;
assert.ok(root, 'ROOT is set');
const page = readFileSync(join(root, 'playground/web/index.html'), 'utf8');
const from = page.indexOf('const docs = { guides: null');
const to = page.indexOf('function showDoc(');
assert.ok(from > 0 && to > from, 'the page still has the part that paints the docs');
const painting = page.slice(from, to).replace('await import("./vendor/marked-12.0.2/marked.esm.js")', '{ marked: null }');

// engine.js beside a ds.js whose start waits for `go`
const engine = async (ds: string): Promise<any> => {
  const dir = mkdtempSync(join(tmpdir(), 'ds-804-'));
  writeFileSync(join(dir, 'package.json'), '{"type":"module"}');
  writeFileSync(join(dir, 'engine.js'), readFileSync(join(root, 'playground/web/engine.js'), 'utf8'));
  writeFileSync(join(dir, 'ds.js'), ds);
  return import(/* @vite-ignore */ pathToFileURL(join(dir, 'engine.js')).href);
};
const GUIDES = `export default () => new Promise((r) => { globalThis.go804 = () => r({ ccall: (f, t, a, [q]) => {
  const topic = JSON.parse(q).manual;
  return JSON.stringify({ manual: topic === "" ? { guides: ["intent", "logic"] } : { text: "# The " + topic } });
} }); });`;

const paint = (e: any, shown: string[], tab = 'docs') => {
  const $ = () => ({ innerHTML: '', querySelectorAll: () => [] });
  const document = { body: { dataset: { tab } } };
  return new Function('$', 'document', 'location', 'ready', 'manual', 'escapeHtml', 'showDoc',
    `${painting}\nreturn paintDocs;`)($, document, { search: '?tab=docs&doc=logic' }, e.ready, e.manual,
    (s: string) => s, (topic: string) => shown.push(topic));
};
const later = () => new Promise((r) => setTimeout(r, 20));

// the page's openDocs and engineLabel, with the words of the page standing in
const said = (e: any, asked: any = e.manual) => {
  const page: Record<string, any> = {};
  const $ = (id: string) => (page[id] ??= { innerHTML: '', textContent: '', querySelectorAll: () => [] });
  const words: Record<string, string> = { noEngine: 'no engine', engineWasm: 'engine: wasm', engineDev: 'engine: dev server' };
  const made = new Function('$', 'document', 'location', 'ready', 'manual', 'escapeHtml', 'showDoc', 'ui',
    `${painting}\nreturn { openDocs, engineLabel };`)($, { body: { dataset: { tab: 'docs' } } }, { search: '' }, e.ready, asked,
    (s: string) => s, () => undefined, (k: string) => words[k]);
  return { page, ...made };
};

describe('what the page says of its engine', () => {
  test('its version beside its name, and none when the engine says none', () => {
    const label = (version?: string) => said({ ready: Promise.resolve() }, () => ({ guides: [], version })).engineLabel;
    assert.equal(label('0.3.0')('wasm'), 'engine: wasm 0.3.0');
    assert.equal(label('0.3.0')('dev'), 'engine: dev server 0.3.0');
    assert.equal(label()('wasm'), 'engine: wasm');
  });

  test('in the Docs tab, why it cannot start', async () => {
    const e = await engine('export default async () => { throw new Error("no wasm"); };');
    const { page, openDocs } = said(e);
    const opened = openDocs();
    await assert.rejects(e.start(), /no wasm/);
    await opened;
    assert.equal(page.docpage.textContent, 'no engine: no wasm');
  });
});

describe('the Docs tab', () => {
  test('painted before the engine has started, waits and shows the guide of the address', async () => {
    const e = await engine(GUIDES);
    const shown: string[] = [];
    const painted = paint(e, shown)();
    const started = e.start();
    await later();
    assert.deepEqual(shown, []);
    (globalThis as any).go804();
    await started;
    await painted;
    assert.deepEqual(shown, ['logic']);
  });

  test('left before the engine has started, does not take the address back', async () => {
    const e = await engine(GUIDES);
    const shown: string[] = [];
    const painted = paint(e, shown, 'home')();
    const started = e.start();
    await later();
    (globalThis as any).go804();
    await started;
    await painted;
    assert.deepEqual(shown, []);
  });

  test('says why when the engine cannot start', async () => {
    const e = await engine('export default async () => { throw new Error("no wasm"); };');
    const painted = paint(e, [])();
    await assert.rejects(e.start(), /no wasm/);
    await assert.rejects(painted, /no wasm/);
  });
});
