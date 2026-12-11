# Playground

driftspec's site (DS-256): a page of tabs, Home, Editor and Docs, in English and Spanish. The Editor
tab edits a driftspec workspace in the browser and draws every diagram beside the text as it is typed,
with twenty-five guided lessons (SREQ-00019-1, DS-201) and, after them, whole examples: `examples/c-inih`
(first), `shop`, `hola`, `states`, and driftspec's own design (`build.py`'s `EXAMPLES`). `?tab=editor`
opens it, and so does any link that names something of it (`?example=`, `?play=`, `?walk=`,
`?select=`, a line). A diagram of `kind: tour` is played step by step in its pane: the message in
the sequence, and the two boxes it joins (DS-245); `?play=<diagram>` in the address starts one. A
`kind: walkthrough` is played with the viewer's own player (`viewer/walkplayer.js` in driftcore, DS-696, DS-1072): its pane
holds the button that starts it, and `?walk=<walkthrough>&step=<n>` opens it at a step.

| Path | What it is |
|---|---|
| `web/` | The page (`index.html`), its engine loader (`engine.js`), the Docs tab (the guides of `doc/manual`, which the engine carries and the page draws with their examples), the editor's colours from the language's own grammar (`highlight.js`: tree-sitter in the browser, with `grammar/queries/highlights.scm`) and `home/`, the example the Home tab shows (two `.ds` files the engine draws when the page loads; `shop.ds` carries one error on purpose). |
| `lessons/NN-*/` | One lesson each: the workspace it starts from and `lesson.json`, its steps. `lessons/README.md` is the curriculum and the step format. |
| `build.py` | Assembles the static site in `site/`: the page, `ds.js` + `ds.wasm`, the grammar (`tree-sitter-driftspec.wasm`, from the same Emscripten build) and its highlight queries, the brand from `doc/assets`, and `examples.json`: the lessons, then whole examples (`examples/shop`, `examples/hola`, `examples/states`, and driftspec's own design, which holds the design of this playground as one of its packages). |

The engine is `drift::ds::api::Browser` (REQ-00113-1) compiled to WebAssembly by the tree itself:

```bash
emcmake cmake -S . -B build-wasm -DCMAKE_BUILD_TYPE=Release && cmake --build build-wasm
python3 playground/build.py                      # -> playground/site
python3 -m http.server 8766 -d playground/site   # http://localhost:8766/  (?lang=es, ?example=06-sequence, ?theme=light)
```

CI builds both on every merge request: the `wasm` job gives `ds.js` and `ds.wasm`, the
`playground-site` job the whole site as an artefact.

## Checks

- `tests/system/python/test_playground.py` (SVER-00023-5, run by the `python` job) replays every lesson
  through the same engine built as `build-py/libds_browser.so` beside the Python face:
  `cmake -S . -B build-py -DDS_PYTHON=ON && cmake --build build-py --target driftspec_python ds_browser`.
- `lessons/replay.py` is that replay by hand, with `--print` for the final files; `lessons/chain.py --from NN --bump`
  carries a changed lesson into the starting files of the ones after it.
- `lessons/browser_check.sh` plays each lesson in headless Chrome with a scripted reader and compares the
  page's final files with the replay's (local tooling: a headless Chrome, the site served on `$PORT`).
