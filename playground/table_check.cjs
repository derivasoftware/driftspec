// The requirements table sorted and filtered by column (DS-270), in headless Chromium over the site playground/build.py
// makes, served on 127.0.0.1: node playground/table_check.cjs <site url> <folder for its screenshots>. Local tooling, not
// CI, like first_visit_check.cjs: it needs Playwright (npm i -D playwright, or NODE_PATH at a folder that has it).
//  1. a header sorts by its column, up, then down, then back to the engine's order with its tree;
//  2. a column's text keeps the rows whose column holds it, and status picks one of its values; the two together;
//  3. what is sorted and filtered stays when the page paints the table again;
//  4. status sorts in its lifecycle, a column keeps its width when its arrow shows, an empty cell is found as none, and
//     while a filter keeps some rows the pane says how many of all.
const { chromium } = require("playwright");
const [SITE, OUT] = process.argv.slice(2);
const ok = (c, what) => { console.log(`${c ? "ok  " : "FAIL"} ${what}`); if (!c) process.exitCode = 1; };
(async () => { const b = await chromium.launch(); try {
  const ctx = await b.newContext({ viewport: { width: 1400, height: 820 }, colorScheme: "light" }); const p = await ctx.newPage(); const errs = [];
  p.on("pageerror", (e) => errs.push(String(e)));
  await p.goto(SITE + "?example=lending&lang=en&theme=light");
  await p.waitForSelector(".reqtable tbody tr", { timeout: 60000 });
  await p.evaluate(() => { let pane = document.querySelector(".reqtable"); while (pane && !pane.querySelector(":scope > h3")) pane = pane.parentElement; pane.querySelector(":scope > h3 button").click(); });
  await p.waitForTimeout(300);
  const rows = () => p.evaluate(() => [...document.querySelectorAll(".reqtable tbody tr")].map((tr) => ({
    id: tr.cells[0].textContent.trim(), title: tr.cells[1].textContent.trim(), status: tr.cells[2].textContent.trim(), indent: parseInt(tr.cells[0].style.paddingLeft) })));
  const header = (n) => p.click(`.reqtable thead tr:first-child th:nth-child(${n})`);
  const mark = (n) => p.evaluate((n) => document.querySelector(`.reqtable thead tr:first-child th:nth-child(${n}) .sort`).textContent, n);
  const engine = await rows();
  await p.screenshot({ path: OUT + "/0-engine-order.png" });
  ok(engine.length > 5 && engine.some((r) => r.indent > 8), `the engine's order with its tree: ${engine.length} rows`);

  // 1. sort by status, up, down, back: in its lifecycle, draft before approved
  const widths = () => p.evaluate(() => [...document.querySelectorAll(".reqtable thead tr:first-child th")].map((th) => Math.round(th.getBoundingClientRect().width)));
  const life = (s) => { const at = ["draft", "approved", "obsolete"].indexOf(s); return at < 0 ? 3 : at; };  // an unknown status last, as the page sorts it
  const before = await widths();
  await header(3); const up = await rows();
  ok(up.every((r, i) => i === 0 || life(up[i - 1].status) <= life(r.status)) && up[0].status === "draft" && (await mark(3)) === "▲", "status sorts up in its lifecycle, draft first, marked ▲");
  const after = await widths();
  ok(JSON.stringify(after) === JSON.stringify(before), `the columns keep their widths when the arrow shows ${JSON.stringify(before)} ${JSON.stringify(after)}`);
  ok(up.every((r) => r.indent === 8), "a sorted table is flat");
  await p.screenshot({ path: OUT + "/1-sorted-by-status.png" });
  await header(3); const down = await rows();
  ok(down.every((r, i) => i === 0 || life(down[i - 1].status) >= life(r.status)) && (await mark(3)) === "▼", "then down, marked ▼");
  await header(3); const back = await rows();
  ok(JSON.stringify(back) === JSON.stringify(engine) && (await mark(3)) === "", "then back to the engine's order, unmarked");
  await header(1); await header(2); const byTitle = await rows();
  ok(byTitle.every((r, i) => i === 0 || byTitle[i - 1].title.localeCompare(r.title, undefined, { numeric: true }) <= 0), "another header sorts by its own column");
  await header(2); await header(2);

  // 2. filter a column by its text, pick a status, both together
  await p.fill('.reqtable .filters input[data-col="1"]', "loan");
  const loans = await rows();
  ok(loans.length > 0 && loans.length < engine.length && loans.every((r) => /loan/i.test(r.title)), `title holding "loan": ${loans.length} rows`);
  ok(loans.every((r) => r.indent === 8), "a filtered table is flat: a row whose parent it hides does not hang under nothing");
  await p.selectOption('.reqtable .filters select[data-col="2"]', "draft");
  const both = await rows();
  ok(both.length > 0 && both.every((r) => /loan/i.test(r.title) && r.status === "draft"), `and status draft: ${both.length} rows`);
  const count = () => p.evaluate(() => document.querySelector(".reqtable").closest(".pane").querySelector("h3 .count").textContent);
  ok((await count()) === `${both.length} of ${engine.length}`, `the pane says how many of all: "${await count()}"`);
  await p.screenshot({ path: OUT + "/2-filtered.png" });

  // 3. painted again (the language changes, and back): the sort and the filters stay
  await header(1);
  await p.click("#lang"); await p.waitForTimeout(500); await p.click("#lang"); await p.waitForTimeout(500);
  const kept = await p.evaluate(() => ({ title: document.querySelector('.reqtable .filters input[data-col="1"]').value,
    status: document.querySelector('.reqtable .filters select[data-col="2"]').value, mark: document.querySelector(".reqtable th.sorted")?.dataset.col }));
  const again = await rows();
  ok(kept.title === "loan" && kept.status === "draft" && kept.mark === "0" && JSON.stringify(again.map((r) => r.id)) === JSON.stringify(both.map((r) => r.id).sort((a, b) => a.localeCompare(b, undefined, { numeric: true }))),
     `painted again, the filters and the sort stay ${JSON.stringify(kept)}`);
  // 4. an empty cell is found as none; the count goes when no filter keeps
  await p.fill('.reqtable .filters input[data-col="1"]', ""); await p.selectOption('.reqtable .filters select[data-col="2"]', "");
  await header(1);
  ok((await count()) === "", "with no filter the pane says no count");
  await p.fill('.reqtable .filters input[data-col="5"]', "none");
  const unproved = await p.evaluate(() => [...document.querySelectorAll(".reqtable tbody tr")].map((tr) => tr.cells[5].textContent.trim()));
  ok(unproved.length > 0 && unproved.every((c) => c === "none"), `proved by none: ${unproved.length} rows, each none`);
  ok(errs.length === 0, `no page errors ${JSON.stringify(errs)}`);
  await ctx.close();
} finally { await b.close(); } })();
