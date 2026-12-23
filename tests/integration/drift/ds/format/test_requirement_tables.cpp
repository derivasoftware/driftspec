#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <vector>

#include "drift/core/emit/SinkFactory.hpp"
#include "drift/core/format/Format.hpp"
#include "drift/core/scene/SceneDocument.hpp"
#include "drift/ds/format/FormatFactory.hpp"
#include "drift/ds/format/RequirementRows.hpp"

namespace {

/// The requirements of a selection as rows, as CSV and as a Markdown table (DS-195), from a scene made here: a use
/// case, a requirement and the one refining it, which a class diagram shows through a member of its box, and one
/// whose parent the scene does not carry.
class TestRequirementTables : public ::testing::Test {
 protected:
  drift::core::scene::SceneDocument document;

  void SetUp() override {
    drift::core::scene::Node box, row, other;
    box.id = "p@m::C";
    box.kind = "unit";
    row.id = "p@m::C::run";
    row.kind = "row";
    row.parent = "p@m::C";
    other.id = "p@m::D";
    other.kind = "unit";
    document.nodes = {box, row, other};
    drift::core::scene::Requirement uc, top, child, orphan;
    uc.id = "UC-00001-1";
    uc.kind = "usecase";
    uc.title = "Run it";
    top.id = "SREQ-00001-1";
    top.kind = "requirement";
    top.title = "The system shall run";
    top.status = "approved";
    child.id = "REQ-00001-1";
    child.kind = "requirement";
    child.title = "C shall run \"fast\", | well\nand long";
    child.status = "draft";
    child.parent = "SREQ-00001-1";
    child.nodes = {"p@m::C::run", "p@m::D"};
    orphan.id = "CST-00002-1";
    orphan.kind = "constraint";
    orphan.title = "It refines what the scene does not carry";
    orphan.parent = "REQ-09999-1";
    document.requirements = {child, orphan, top, uc};
    drift::core::scene::Verification v, w;
    v.id = "VER-00001-1";
    v.requirements = {"REQ-00001-1"};
    w.id = "VER-00002-1";
    w.requirements = {"REQ-00001-1", "SREQ-00001-1"};
    document.verifications = {v, w};
    document.diagrams = {{"CL_C", "class", {"p@m::C"}}, {"CL_E", "class", {}}};
  }

  std::string written(const std::string& format, const std::vector<std::string>& ids) const {
    drift::core::format::FormatOptions options;
    options.focus = ids;
    const auto sink = drift::core::emit::SinkFactory::json(false);
    return drift::ds::format::FormatFactory::scene().at(format)->write(document, options, *sink);
  }

  static std::vector<std::string> ids(const std::vector<drift::ds::format::RequirementRow>& rows) {
    std::vector<std::string> out;
    for (const auto& r : rows) out.push_back(r.id);
    return out;
  }
};

/// A diagram selects the requirements it shows by the report's rule, a member counting for its box; no diagram selects
/// every one, in the report's order, use cases first and one whose parent is missing at the top of its own tree; a
/// diagram the scene does not hold selects nothing; each row says what it refines, realises it and verifies it.
// @verifies VER-01512-1
TEST_F(TestRequirementTables, ADiagramSelectsWhatItShowsInTheReportsOrderAndEachRowSaysWhatRealisesAndVerifiesIt) {
  using drift::ds::format::RequirementRows;
  const auto all = RequirementRows::selected(document, "");
  ASSERT_TRUE(all.has_value());
  EXPECT_EQ(ids(RequirementRows::of(document, *all)),
            (std::vector<std::string>{"UC-00001-1", "SREQ-00001-1", "REQ-00001-1", "CST-00002-1"}));
  const auto shown = RequirementRows::selected(document, "CL_C");
  ASSERT_TRUE(shown.has_value());
  const auto rows = RequirementRows::of(document, *shown);
  ASSERT_EQ(ids(rows), (std::vector<std::string>{"REQ-00001-1"}));
  EXPECT_EQ(rows[0].refines, "SREQ-00001-1");
  EXPECT_EQ(rows[0].realisedBy, (std::vector<std::string>{"m::C::run", "m::D"}));
  EXPECT_EQ(rows[0].verifiedBy, (std::vector<std::string>{"VER-00001-1", "VER-00002-1"}));
  EXPECT_TRUE(RequirementRows::of(document, *RequirementRows::selected(document, "CL_E")).empty());
  EXPECT_FALSE(RequirementRows::selected(document, "CL_None").has_value());
}

/// CSV as RFC 4180 writes it: a header, CRLF after each record, a field with a comma, a quote or a line break quoted
/// with its quotes doubled, a list of identities one field.
// @verifies VER-01513-1
TEST_F(TestRequirementTables, TheCsvIsAHeaderAndOneRecordPerRowAsRfc4180QuotesThem) {
  EXPECT_EQ(written("csv", {"REQ-00001-1", "UC-00001-1"}),
            "id,kind,title,status,refines,realised by,verified by\r\n"
            "UC-00001-1,usecase,Run it,,,,\r\n"
            "REQ-00001-1,requirement,\"C shall run \"\"fast\"\", | well\nand long\",draft,SREQ-00001-1,m::C::run; m::D,"
            "VER-00001-1; VER-00002-1\r\n");
}

/// A Markdown table as GitHub-flavoured Markdown writes it: a header, its delimiter row, one row each, a | in a cell
/// escaped and a line break as <br>.
// @verifies VER-01514-1
TEST_F(TestRequirementTables, TheMarkdownTableEscapesABarAndALineBreakInACell) {
  EXPECT_EQ(written("md", {"REQ-00001-1", "SREQ-00001-1"}),
            "| id | kind | title | status | refines | realised by | verified by |\n"
            "| --- | --- | --- | --- | --- | --- | --- |\n"
            "| SREQ-00001-1 | requirement | The system shall run | approved |  |  | VER-00002-1 |\n"
            "| REQ-00001-1 | requirement | C shall run \"fast\", \\| well<br>and long | draft | SREQ-00001-1 | m::C::run; m::D | "
            "VER-00001-1; VER-00002-1 |\n");
}

}  // namespace
