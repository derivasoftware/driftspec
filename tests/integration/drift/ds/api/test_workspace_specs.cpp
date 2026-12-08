#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <vector>

#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/query/Query.hpp"

namespace {

using drift::ds::api::Files;
using drift::ds::api::Output;
using drift::ds::api::Workspace;

/// Several workspaces read at once, each a spec (REQ-00906-1, REQ-00907-1, REQ-00908-1): the loaded model, through the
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

TEST_F(TestWorkspaceSpecs, TwoSpecsThatWouldShareANameAreRefusedNamingBothFolders) {
  // two folders called design, both writing p and q: neither has a top package of its own
  const Files files{{"one/design/a.ds", "package p {\n}\npackage q {\n}\n"}, {"two/design/b.ds", "package p {\n}\npackage q {\n}\n"}};
  try {
    (void)Workspace::madeFor(metamodel, files, Output::Model, "", 1, "", "", {"one/design", "two/design"});
    FAIL() << "two specs named design were read";
  } catch (const std::invalid_argument& e) {
    const std::string why = e.what();
    EXPECT_NE(why.find("one/design"), std::string::npos) << why;
    EXPECT_NE(why.find("two/design"), std::string::npos) << why;
    EXPECT_NE(why.find("top package"), std::string::npos) << why;
  }
}

TEST_F(TestWorkspaceSpecs, TheSpecsQuestionListsTheSpecsReadAndTheOnesNamedUnread) {
  Files files = twoSpecs();
  files["spec/design/more.ds"] =
      "package driftspec {\n"
      "  module more {\n"
      "    class Later {\n"
      "      @requirement drftcore:REQ-00001-1\n"  // a misspelt spec: silent, and listed
      "      - refs other: argos@core::Thing\n"
      "    }\n"
      "  }\n"
      "}\n";
  const Workspace both = Workspace::madeFor(metamodel, files, Output::Model, "", 1, "", "", {"spec/design", "core/design"});
  std::vector<std::string> said;
  for (const auto& a : drift::ds::query::Query(both.model(), metamodel).ask("specs", ""))
    said.push_back(a.kind + " " + a.id + " " + a.detail);
  EXPECT_EQ(said, (std::vector<std::string>{"read driftspec spec/design", "read driftcore core/design",
                                            "not-read argos named, and not given", "not-read drftcore named, and not given"}));
  EXPECT_TRUE(both.model().findings().empty()) << both.model().findings().front().message;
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
