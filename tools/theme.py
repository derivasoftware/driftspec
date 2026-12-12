#!/usr/bin/env python3
"""The pages' theme regions, written from the theme (DS-393).

Each page DriftSpec writes keeps its colours between two markers,
`/* theme: <page>, written from the theme ... */` and `/* end theme: <page> */`; what lies between is what
the theme's writer for that page writes (ds_theme <page>). The values live once, in src/ds/theme/DrawingPalette.cpp (DS-647).

    python3 tools/theme.py --ds-theme build/ds_theme --viewer-dir <driftcore>/viewer --check    # every region as the theme writes it, or exit 1
    python3 tools/theme.py --ds-theme build/ds_theme --viewer-dir <driftcore>/viewer --write    # rewrite every region from the theme

The viewer's files are driftcore's (DS-1071/DS-1072): --viewer-dir names them, DRIFTCORE_VIEWER_DIR in the build;
the live session's page is driftcore's too (DS-1072), python/drift_core/live/live_page.py beside that folder.
--check may read the copy the build fetched (DRIFTCORE_VIEWER_DIR). --write rewrites the viewer's regions in
the folder it is given, so point it at a driftcore checkout and send that half as a driftcore change: written
into the fetched copy, it is lost at the next fetch. (Until the palette moves into driftcore, a colour of the
viewer changes in two repositories.)
"""
from __future__ import annotations

import argparse
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
VIEWER_PAGES = {
    "viewer": "scene.html",
    "viewer-night": "themes/night.css",
    "live": "../python/drift_core/live/live_page.py",  # the live session's page, driftcore's too (DS-1072)
}
PAGES = {
    "playground": "playground/web/index.html",
    "design-page": "tools/design_page.py",
}


def region(text: str, page: str) -> tuple[int, int]:
    """Where a page's region starts and ends in its text: the line after its opening marker, and its closing marker."""
    begin = re.search(r"/\* theme: " + re.escape(page) + r", [^\n]*\*/\n", text)
    end = text.find("/* end theme: " + page + " */")
    if not begin or end < begin.end():
        raise SystemExit(f"{page}: no theme markers in its page")
    return begin.end(), end


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--ds-theme", required=True, help="the ds_theme the build made")
    parser.add_argument("--viewer-dir", required=True, help="driftcore's viewer files (DRIFTCORE_VIEWER_DIR)")
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--check", action="store_true")
    mode.add_argument("--write", action="store_true")
    args = parser.parse_args()
    stale = []
    viewer = pathlib.Path(args.viewer_dir)
    files = {page: viewer / path for page, path in VIEWER_PAGES.items()} | {page: ROOT / path for page, path in PAGES.items()}
    for page, file in files.items():
        path = str(file)
        text = file.read_text()
        start, end = region(text, page)
        written = subprocess.run([args.ds_theme, page], check=True, capture_output=True, text=True).stdout
        if text[start:end] == written:
            continue
        if args.write:
            file.write_text(text[:start] + written + text[end:])
            print(f"rewrote {path}")
        else:
            stale.append(path)
    for path in stale:
        print(f"{path}: its theme region differs from what the theme writes; run tools/theme.py --write", file=sys.stderr)
    return 1 if stale else 0


if __name__ == "__main__":
    sys.exit(main())
