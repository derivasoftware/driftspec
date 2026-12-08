#include <gtest/gtest.h>

#include "drift/ds/model/Specs.hpp"

namespace {

using drift::ds::model::Specs;

// driftspec's design writes a package driftcore beside its own (its copies), driftcore's writes only its own
Specs coreAndSpec() {
  return Specs::of({"spec/design", "core/design/"},
                   {{"spec/design/a.ds", {"driftspec"}}, {"spec/design/copy.ds", {"driftcore"}}, {"core/design/ds/b.ds", {"driftcore"}}});
}

TEST(TestSpecs, EachFolderIsNamedAfterTheTopPackageOnlyItWrites) {
  const Specs specs = coreAndSpec();
  ASSERT_TRUE(specs.several());
  EXPECT_EQ(specs.names(), (std::vector<std::string>{"driftspec", "driftcore"}));
  EXPECT_EQ(specs.specOf("spec/design/copy.ds"), "driftspec");
  EXPECT_EQ(specs.specOf("core/design/ds/b.ds"), "driftcore");
}

TEST(TestSpecs, AFolderThatWritesNoTopPackageOfItsOwnIsNamedAfterTheFolder) {
  const Specs specs = Specs::of({"one/design", "two/shared"}, {{"one/design/a.ds", {"p", "q"}}, {"two/shared/b.ds", {"p", "q"}}});
  EXPECT_EQ(specs.names(), (std::vector<std::string>{"design", "shared"}));
}

TEST(TestSpecs, OneSpecNamesNothingAndQualifiesNothing) {
  const Specs specs = Specs::of({"design"}, {{"design/a.ds", {"driftspec", "driftcore"}}});
  EXPECT_FALSE(specs.several());
  EXPECT_EQ(specs.specOf("design/a.ds"), "");
  EXPECT_EQ(specs.artefact("REQ-00001-1", "design/a.ds"), "REQ-00001-1");
  EXPECT_EQ(specs.artefact("driftcore:REQ-00001-1", "design/a.ds"), "REQ-00001-1");  // a package it writes
  EXPECT_EQ(specs.artefact("argos:REQ-00001-1", "design/a.ds"), "");                 // a spec not read
}

TEST(TestSpecs, WithSeveralAnArtefactIsItsSpecAndItsId) {
  const Specs specs = coreAndSpec();
  EXPECT_EQ(specs.artefact("REQ-00349-1", "spec/design/a.ds"), "driftspec:REQ-00349-1");
  EXPECT_EQ(specs.artefact("REQ-00349-1", "core/design/ds/b.ds"), "driftcore:REQ-00349-1");
  EXPECT_EQ(specs.artefact("driftcore:REQ-00349-1", "spec/design/a.ds"), "driftcore:REQ-00349-1");
  EXPECT_EQ(specs.artefact("driftspec:REQ-00349-1", "spec/design/a.ds"), "driftspec:REQ-00349-1");
  EXPECT_EQ(specs.artefact("argos:BOK-00274-1", "spec/design/a.ds"), "");
}

TEST(TestSpecs, ANameUnderATopPackageNoFileWritesNamesASpecNotRead) {
  const Specs specs = Specs::of({"design"}, {{"design/a.ds", {"driftspec"}}});
  EXPECT_TRUE(specs.namesUnread("driftcore@drift@core::finding::Finding"));
  EXPECT_FALSE(specs.namesUnread("driftspec@drift@ds::model::Model"));  // written
  EXPECT_FALSE(specs.namesUnread("driftspc@drift@ds::model::Model"));   // a slip of one written: said
  EXPECT_FALSE(specs.namesUnread("model::Model"));                      // not written whole
}

}  // namespace
