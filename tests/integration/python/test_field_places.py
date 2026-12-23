"""Where each field is written, as the Python face gives it (REQ-01772-2): a host changes one and no other byte."""

import driftspec

__verifies__ = ("VER-01772-1",)

DESIGN = (
    "package p {\n"
    "  constraint CST-00001-1 {\n"
    "    title: Hierve el té   // a note\n"
    "    status: draft\n"
    "    bok:\n"
    "      BOK-00001-1\n"
    "      BOK-00002-1\n"
    "  }\n"
    "}\n"
)


def stretch(text: bytes, place: driftspec.Location) -> slice:
    starts = [0]
    for line in text.splitlines(keepends=True):
        starts.append(starts[-1] + len(line))
    return slice(
        starts[place.line - 1] + place.column - 1,
        starts[place.end_line - 1] + place.end_column - 1,
    )


class TestFieldPlaces:
    def test_an_entity_says_where_each_field_is_written(self):
        written = driftspec.Workspace({"a.ds": DESIGN}).places("CST-00001-1")
        text = DESIGN.encode()
        assert [(w.key, text[stretch(text, w.value)].decode()) for w in written] == [
            ("title", "Hierve el té"),
            ("status", "draft"),
            ("bok", "BOK-00001-1\n      BOK-00002-1"),
        ]
        status = written[1]
        at = stretch(text, status.value)
        changed = text[: at.start] + b"approved" + text[at.stop :]
        assert changed.decode() == DESIGN.replace("draft", "approved")
        assert text[stretch(text, status.location)] == b"status: draft"

    def test_a_typed_entity_carries_none(self):
        workspace = driftspec.Workspace({"a.ds": DESIGN})
        assert workspace.places("nobody") == ()
        entity = workspace.find("CST-00001-1")
        assert not hasattr(entity, "written")
        assert entity == workspace.model().find("CST-00001-1")
