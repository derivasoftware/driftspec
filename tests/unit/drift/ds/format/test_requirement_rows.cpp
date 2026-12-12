#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/emit/SinkFactory.hpp"
#include "drift/core/format/Format.hpp"
#include "drift/ds/format/RequirementRows.hpp"
#include "drift/ds/format/RequirementsCsv.hpp"
#include "drift/ds/format/RequirementsTable.hpp"

namespace {

/// One requirement refined by another, the child selected alone: it is still found under its parent.
drift::core::scene::SceneDocument twoRequirements() {
  drift::core::scene::SceneDocument document;
  drift::core::scene::Requirement top, child;
  top.id = "SREQ-00001-1";
  top.kind = "requirement";
  top.title = "a, b";
  child.id = "REQ-00001-1";
  child.kind = "requirement";
  child.title = "x|y";
  child.parent = "SREQ-00001-1";
  document.requirements = {child, top};
  return document;
}

TEST(TestRequirementRows, AChildSelectedWithoutItsParentIsStillReachedUnderIt) {
  const auto rows = drift::ds::format::RequirementRows::of(twoRequirements(), {"REQ-00001-1"});
  ASSERT_EQ(rows.size(), 1u);
  EXPECT_EQ(rows[0].id, "REQ-00001-1");
  EXPECT_EQ(rows[0].refines, "SREQ-00001-1");
  EXPECT_TRUE(drift::ds::format::RequirementRows::of(twoRequirements(), {}).empty());
}

TEST(TestRequirementRows, AChainOfRefinesUnderATopListsEachOnceInItsOrder) {
  drift::core::scene::SceneDocument document = twoRequirements();
  document.requirements[1].parent = "REQ-00001-1";  // SREQ refines REQ: a chain, not a cycle (one parent each)
  drift::core::scene::Requirement top;
  top.id = "SREQ-00009-1";
  top.kind = "requirement";
  document.requirements.push_back(top);
  document.requirements[0].parent = "SREQ-00009-1";  // REQ refines a top one, and SREQ refines REQ
  const auto rows = drift::ds::format::RequirementRows::of(document, {"SREQ-00009-1", "REQ-00001-1", "SREQ-00001-1"});
  ASSERT_EQ(rows.size(), 3u);
  EXPECT_EQ(rows[0].id, "SREQ-00009-1");
  EXPECT_EQ(rows[1].id, "REQ-00001-1");
  EXPECT_EQ(rows[2].id, "SREQ-00001-1");
}

TEST(TestRequirementsCsv, IsNamedCsvAndQuotesAFieldWithAComma) {
  const drift::ds::format::RequirementsCsv csv;
  EXPECT_EQ(csv.name(), "csv");
  drift::core::format::FormatOptions options;
  options.focus = {"SREQ-00001-1"};
  const auto sink = drift::core::emit::SinkFactory::json(false);
  EXPECT_NE(csv.write(twoRequirements(), options, *sink).find("SREQ-00001-1,requirement,\"a, b\",,,,\r\n"), std::string::npos);
}

TEST(TestRequirementsTable, IsNamedMdAndEscapesABar) {
  const drift::ds::format::RequirementsTable table;
  EXPECT_EQ(table.name(), "md");
  drift::core::format::FormatOptions options;
  options.focus = {"REQ-00001-1"};
  const auto sink = drift::core::emit::SinkFactory::json(false);
  EXPECT_NE(table.write(twoRequirements(), options, *sink).find("| REQ-00001-1 | requirement | x\\|y |"), std::string::npos);
}

}  // namespace
