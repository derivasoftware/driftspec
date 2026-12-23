"""Every link of a document to another leads somewhere (VER-00838-1, DS-832): the file is there, and so is the heading."""

from __future__ import annotations

import pathlib
import re

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[3]
DOCUMENTS = [
    ROOT / name for name in ("README.md", "CONTRIBUTING.md", "SECURITY.md")
] + sorted((ROOT / "doc/manual").glob("*.md"))


def anchors(document: pathlib.Path) -> set[str]:
    """The anchors of a Markdown document's headings, as GitLab and GitHub make them."""
    text = re.sub(
        r"^```.*?^```", "", document.read_text(encoding="utf-8"), flags=re.S | re.M
    )
    headings = re.findall(r"^#+ +(.+?) *$", text, re.M)
    return {re.sub(r"[^\w\- ]", "", h.lower()).replace(" ", "-") for h in headings}


class TestDocumentLinks:
    @pytest.mark.verifies("VER-00838-1")
    def test_every_link_leads_to_a_file_and_a_heading_that_are_there(self):
        broken = []
        for document in DOCUMENTS:
            text = re.sub(
                r"^```.*?^```",
                "",
                document.read_text(encoding="utf-8"),
                flags=re.S | re.M,
            )
            for link in re.findall(r"\]\(([^)\s]+)\)", re.sub(r"`[^`\n]*`", "", text)):
                if re.match(r"[a-z]+:", link):
                    continue
                path, _, anchor = link.partition("#")
                target = (document.parent / path) if path else document
                if not target.exists() or (
                    anchor and target.suffix == ".md" and anchor not in anchors(target)
                ):
                    broken.append(f"{document.relative_to(ROOT)}: {link}")
        assert broken == []
