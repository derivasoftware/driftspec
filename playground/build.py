"""Assemble the playground as a static site (DS-204).

    python3 playground/build.py [--wasm build-wasm] [--out playground/site]

Writes the page, the engine (ds.js, ds.wasm from an Emscripten build of the tree, see
REQ-00113-1), the brand, and examples.json: the lessons, in order, then the examples (DS-236). Serve the folder as static files, for instance
`python3 -m http.server -d playground/site`.
"""

from __future__ import annotations

import argparse
import json
import pathlib
import shutil

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent


def workspace(folder: pathlib.Path) -> dict[str, str]:
    return {
        str(p.relative_to(folder)): p.read_text() for p in sorted(folder.rglob("*.ds"))
    }


def whole_design() -> dict[str, str]:
    """driftspec's own design with the playground's, which is one of its packages kept beside its code."""
    return {
        **workspace(ROOT / "design"),
        **{f"playground/{k}": v for k, v in workspace(HERE / "design").items()},
    }


def lesson_files(folder: pathlib.Path, lesson: dict) -> dict[str, str]:
    """The files a lesson starts from: its own, over driftspec's whole design when it walks it (`"workspace": "driftspec"`)."""
    files = whole_design() if lesson.get("workspace") == "driftspec" else {}
    return {
        **files,
        **workspace(folder),
    }  # what the lesson adds of its own goes with it


def examples() -> list[dict]:
    """The lessons the page offers, in their order: the small ones first, then those that walk a whole workspace,
    the tour among them (DS-510)."""
    out = []
    folders = sorted(
        p for p in (HERE / "lessons").iterdir() if (p / "lesson.json").exists()
    )
    walks = lambda folder: bool(
        json.loads((folder / "lesson.json").read_text()).get("workspace")
    )
    for folder in sorted(folders, key=lambda folder: (walks(folder), folder.name)):
        lesson = json.loads((folder / "lesson.json").read_text())
        out.append(
            {
                "name": lesson["title"]["en"],
                "id": folder.name,
                "files": lesson_files(folder, lesson),
                "lesson": lesson,
            }
        )
    return out


# whole workspaces offered after the lessons: a small system, the shop of the model audit, and driftspec's own design
EXAMPLES = [
    (
        "c-inih",
        {
            "en": "Example: inih, a C project as an architect reads it",
            "es": "Ejemplo: inih, un proyecto en C como lo lee un arquitecto",
        },
        ROOT / "examples" / "c-inih",
    ),
    (
        "shop",
        {
            "en": "Example: a shop, from the promise to the code",
            "es": "Ejemplo: una tienda, de la promesa al código",
        },
        ROOT / "examples" / "shop",
    ),
    (
        "lending",
        {
            "en": "Example: a library that lends, from its promises to their proofs",
            "es": "Ejemplo: una biblioteca que presta, de sus promesas a sus pruebas",
        },
        ROOT / "examples" / "lending",
    ),
    (
        "hola",
        {
            "en": "Example: hola, a greeting service in four boxes",
            "es": "Ejemplo: hola, un servicio de saludos en cuatro cajas",
        },
        ROOT / "examples" / "hola",
    ),
    (
        "states",
        {
            "en": "Example: a connection, a machine that is checked",
            "es": "Ejemplo: una conexión, una máquina que se comprueba",
        },
        ROOT / "examples" / "states",
    ),
    (
        "driftspec",
        {
            "en": "Example: the design of driftspec itself",
            "es": "Ejemplo: el diseño del propio driftspec",
        },
        ROOT / "design",
    ),
]


def showcases() -> list[dict]:
    """The examples the page offers after the lessons: whole workspaces that check clean."""
    return [
        {
            "name": title["en"],
            "id": key,
            "title": title,
            "files": whole_design() if key == "driftspec" else workspace(folder),
            "group": "examples",
        }
        for key, title, folder in EXAMPLES
    ]


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--wasm",
        default=str(ROOT / "build-wasm"),
        help="the Emscripten build that holds ds.js and ds.wasm",
    )
    parser.add_argument("--out", default=str(HERE / "site"))
    # the viewer's files are driftcore's (DS-1072): the ones the Emscripten build fetched, unless named
    parser.add_argument(
        "--viewer-dir",
        default=None,
        help="driftcore's viewer files; default <wasm>/_deps/driftcore-src/viewer",
    )
    args = parser.parse_args()
    out = pathlib.Path(args.out)
    if out.exists():
        shutil.rmtree(out)
    shutil.copytree(HERE / "web", out)
    for name in ("ds.js", "ds.wasm", "tree-sitter-driftspec.wasm"):
        shutil.copy(pathlib.Path(args.wasm) / name, out / name)
    # the editor is coloured by the grammar's own queries, the ones every other editor reads (DS-269)
    shutil.copy(ROOT / "grammar" / "queries" / "highlights.scm", out / "highlights.scm")
    # a drawing at rest and lit is one script, the viewer's: the page loads it, no copy of it lives here (DS-491)
    viewer = (
        pathlib.Path(args.viewer_dir)
        if args.viewer_dir
        else pathlib.Path(args.wasm) / "_deps" / "driftcore-src" / "viewer"
    )
    shutil.copy(viewer / "drawings.js", out / "drawings.js")
    shutil.copy(
        viewer / "walkplayer.js", out / "walkplayer.js"
    )  # the walkthroughs' player, the viewer's (DS-696)
    # the engine compiled into the page carries third-party code: its notices go with it (DS-284)
    for name in (
        "LICENSE",
        "NOTICE",
        "THIRD_PARTY_NOTICES.md",
    ):  # the licence and the notices go with it (DS-287)
        shutil.copy(ROOT / name, out / name)
    (out / "brand").mkdir()
    for name in (
        "driftspec-lockup-h.svg",
        "driftspec-lockup-h-light.svg",
        "driftspec-tile.svg",
        "driftspec-icon-180.png",
        "deriva-lockup-h.svg",
        "deriva-lockup-h-light.svg",
    ):
        shutil.copy(ROOT / "doc" / "assets" / name, out / "brand" / name)
    (out / "examples.json").write_text(json.dumps(examples() + showcases()))
    print(f"playground site in {out}")


if __name__ == "__main__":
    main()
