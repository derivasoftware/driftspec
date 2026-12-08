#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

using drift::ds::api::Files;
using drift::ds::api::Output;
using drift::ds::api::Workspace;

/// Several workspaces read at once, each a spec (REQ-00900-1, REQ-00901-1, REQ-00902-1): the loaded model, through the
/// workspace that every door makes.
class TestWorkspaceSpecs : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;

  // driftcore declares REQ-00001-1 on its Finding; driftspec declares its own REQ-00001-1, and its Checker answers to
  // both: its own by a bare number, driftcore's by driftcore:
  static Files twoSpecs() {
    return {{"core/design/core.ds",
             "package driftcore {\n"
             "  requirement REQ-00001-1 {\n"
             "    title: A finding shall have a code\n"
             "  }\n"
             "  module finding {\n"
             "    class Finding {\n"
             "      @requirement REQ-00001-1\n"
             "    }\n"
             "  }\n"
             "}\n"},
            {"spec/design/spec.ds",
             "package driftspec {\n"
             "  requirement REQ-00001-1 {\n"
             "    title: The checker shall report findings\n"
             "  }\n"
             "  module check {\n"
             "    class Checker {\n"
             "      @requirement REQ-00001-1\n"
             "      @requirement driftcore:REQ-00001-1\n"
             "      - refs found: driftcore@finding::Finding\n"
             "    }\n"
             "  }\n"
             "}\n"}};
  }

  static bool relates(const drift::ds::model::Model& model, const std::string& kind, const std::string& from, const std::string& to) {
    for (const auto& r : model.index().ofKind(kind))
      if (r.from == from && r.to == to) return true;
    return false;
  }
};

TEST_F(TestWorkspaceSpecs, TwoSpecsGiveOneModelInWhichANameMeansTheEntityTheOtherDeclares) {
  const Workspace both = Workspace::madeFor(metamodel, twoSpecs(), Output::Model, "", 1, "", "", {"spec/design", "core/design"});
  const drift::ds::model::Model& model = both.model();
  EXPECT_TRUE(model.findings().empty()) << model.findings().front().message;
  EXPECT_TRUE(relates(model, "refs", "driftspec@check::Checker::found", "driftcore@finding::Finding") ||
              relates(model, "refs", "driftspec@check::Checker", "driftcore@finding::Finding"));
}

TEST_F(TestWorkspaceSpecs, WithTwoSpecsOneNumberIsTwoArtefactsEachNamedByItsSpec) {
  const Workspace both = Workspace::madeFor(metamodel, twoSpecs(), Output::Model, "", 1, "", "", {"spec/design", "core/design"});
  const drift::ds::model::Model& model = both.model();
  ASSERT_NE(model.find("driftcore:REQ-00001-1"), nullptr);
  ASSERT_NE(model.find("driftspec:REQ-00001-1"), nullptr);
  EXPECT_EQ(model.find("REQ-00001-1"), nullptr);
  EXPECT_TRUE(relates(model, "satisfies", "driftspec@check::Checker", "driftspec:REQ-00001-1"));
  EXPECT_TRUE(relates(model, "satisfies", "driftspec@check::Checker", "driftcore:REQ-00001-1"));
  EXPECT_TRUE(relates(model, "satisfies", "driftcore@finding::Finding", "driftcore:REQ-00001-1"));
}

TEST_F(TestWorkspaceSpecs, ASpecReadAloneSaysWhatItSaidAndItsReferencesIntoTheOtherAreSilent) {
  Files alone = twoSpecs();
  alone.erase("core/design/core.ds");
  const Workspace spec = Workspace::madeFor(metamodel, alone, Output::Model, "", 1, "", "", {"spec/design"});
  const drift::ds::model::Model& model = spec.model();
  EXPECT_TRUE(model.findings().empty()) << model.findings().front().message;
  ASSERT_NE(model.find("REQ-00001-1"), nullptr);  // bare: one spec qualifies nothing
  EXPECT_EQ(model.find("driftcore@finding::Finding"), nullptr);
  EXPECT_FALSE(relates(model, "satisfies", "driftspec@check::Checker", "driftcore:REQ-00001-1"));
}

TEST_F(TestWorkspaceSpecs, ANameOneLetterOffASpecReadIsStillSaid) {
  const Workspace spec = Workspace::madeFor(metamodel,
                                            {{"design/a.ds",
                                              "package driftspec {\n"
                                              "  module check {\n"
                                              "    class Checker {\n"
                                              "      @consumes driftspc@check::Checker\n"
                                              "    }\n"
                                              "  }\n"
                                              "}\n"}},
                                            Output::Model, "", 1, "", "", {"design"});
  bool said = false;
  for (const auto& f : spec.model().findings()) said = said || f.code == "W-REF-UNDECLARED";
  EXPECT_TRUE(said);
}

}  // namespace
