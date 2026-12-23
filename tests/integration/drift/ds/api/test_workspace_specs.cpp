// @verifies VER-00961-1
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

// @verifies VER-00906-1
TEST_F(TestWorkspaceSpecs, TwoSpecsGiveOneModelInWhichANameMeansTheEntityTheOtherDeclares) {
  const Workspace both = Workspace::madeFor(metamodel, twoSpecs(), Output::Model, "", 1, "", "", {"spec/design", "core/design"});
  const drift::ds::model::Model& model = both.model();
  EXPECT_TRUE(model.findings().empty()) << model.findings().front().message;
  EXPECT_TRUE(relates(model, "refs", "driftspec@check::Checker::found", "driftcore@finding::Finding") ||
              relates(model, "refs", "driftspec@check::Checker", "driftcore@finding::Finding"));
}

// @verifies VER-00907-1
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

// @verifies VER-00907-1
// @verifies VER-00908-1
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

// @verifies VER-00906-1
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

// @verifies VER-00910-1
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

// @verifies VER-00960-1
TEST_F(TestWorkspaceSpecs, ARequirementNamesWhatSatisfiesItByItsKind) {
  Files files = twoSpecs();
  files["spec/design/links.ds"] =
      "package driftspec {\n"
      "  requirement REQ-00002-1 {\n"
      "    title: A finding shall say where it was read\n"
      "    @class driftcore@finding::Finding\n"
      "    @module driftspec@check\n"
      "  }\n"
      "}\n";
  const Workspace both = Workspace::madeFor(metamodel, files, Output::Model, "", 1, "", "", {"spec/design", "core/design"});
  EXPECT_TRUE(both.model().findings().empty()) << both.model().findings().front().message;
  EXPECT_TRUE(relates(both.model(), "satisfies", "driftcore@finding::Finding", "driftspec:REQ-00002-1"));
  EXPECT_TRUE(relates(both.model(), "satisfies", "driftspec@check", "driftspec:REQ-00002-1"));
}

// @verifies VER-00960-1
TEST_F(TestWorkspaceSpecs, ATemplateIsNamedWithoutItsArity) {
  Files files = twoSpecs();
  files["core/design/box.ds"] =
      "package driftcore {\n"
      "  module finding {\n"
      "    class Box<T> {\n"
      "    }\n"
      "  }\n"
      "}\n";
  files["spec/design/links.ds"] =
      "package driftspec {\n"
      "  requirement REQ-00002-1 {\n"
      "    title: A finding shall say where it was read\n"
      "    @class driftcore@finding::Box\n"
      "  }\n"
      "}\n";
  const Workspace both = Workspace::madeFor(metamodel, files, Output::Model, "", 1, "", "", {"spec/design", "core/design"});
  EXPECT_TRUE(both.model().findings().empty());
  EXPECT_TRUE(relates(both.model(), "satisfies", "driftcore@finding::Box<1>", "driftspec:REQ-00002-1"));
}

// @verifies VER-00960-1
TEST_F(TestWorkspaceSpecs, AnEntityNamedAsAnotherKindIsSaid) {
  Files files = twoSpecs();
  files["spec/design/links.ds"] =
      "package driftspec {\n"
      "  requirement REQ-00002-1 {\n"
      "    title: A finding shall say where it was read\n"
      "    @module driftcore@finding::Finding\n"
      "  }\n"
      "}\n";
  const Workspace both = Workspace::madeFor(metamodel, files, Output::Model, "", 1, "", "", {"spec/design", "core/design"});
  ASSERT_EQ(both.model().findings().size(), 1u);
  EXPECT_EQ(both.model().findings().front().code, "E-RELATION-KIND");
  EXPECT_NE(both.model().findings().front().message.find("write @class"), std::string::npos) << both.model().findings().front().message;
  EXPECT_FALSE(relates(both.model(), "satisfies", "driftcore@finding::Finding", "driftspec:REQ-00002-1"));
}

// @verifies VER-00960-1
TEST_F(TestWorkspaceSpecs, AConstraintNamesWhatObeysItAndALinkIntoASpecNotReadIsSilent) {
  Files files = twoSpecs();
  files.erase("core/design/core.ds");
  files["spec/design/links.ds"] =
      "package driftspec {\n"
      "  constraint CST-00001-1 {\n"
      "    title: The checker shall run in one thread\n"
      "    @class driftspec@check::Checker\n"
      "    @class driftcore@finding::Finding\n"
      "  }\n"
      "}\n";
  const Workspace alone = Workspace::madeFor(metamodel, files, Output::Model, "", 1, "", "", {"spec/design"});
  EXPECT_TRUE(alone.model().findings().empty()) << alone.model().findings().front().message;
  EXPECT_TRUE(relates(alone.model(), "constrained-by", "driftspec@check::Checker", "CST-00001-1"));
  EXPECT_EQ(alone.model().find("driftcore@finding::Finding"), nullptr);  // no expected node for the spec not read
}

TEST_F(TestWorkspaceSpecs, ARequirementSatisfiedOnlyInASpecNotReadIsNotUnrealised) {
  const auto open = [&](const std::string& by) {
    const Files files{{"spec/design/req.ds",
                       "package driftspec {\n"
                       "  requirement REQ-00003-1 {\n"
                       "    title: A finding shall have a code\n"
                       "    status: approved\n"
                       "    @class " +
                           by +
                           "\n"
                           "    verification VER-00003-1 {\n"
                           "      title: A test reads a code\n"
                           "      method: test\n"
                           "      tests: tests/test_code.py::test_code\n"
                           "    }\n"
                           "  }\n"
                           "  module check {\n"
                           "    class Checker {\n"
                           "    }\n"
                           "  }\n"
                           "}\n"}};
    const Workspace w = Workspace::madeFor(metamodel, files, Output::Model, "", 1, "", "", {"spec/design"});
    std::vector<std::string> codes;  // what is said and what is open
    for (const auto& f : w.model().findings()) codes.push_back(f.code);
    for (const auto& f : w.model().coverage()) codes.push_back(f.code);
    return codes;
  };
  EXPECT_TRUE(open("driftcore@finding::Finding").empty());  // satisfied in driftcore, which was not read
  EXPECT_TRUE(open("driftspec@check::Checker").empty());    // satisfied here
  // a name of the spec read that is missing is said, as any name nobody declares
  EXPECT_EQ(open("driftspec@check::Nobody"), (std::vector<std::string>{"W-REF-UNDECLARED"}));
}

TEST_F(TestWorkspaceSpecs, ARuleIntoASpecNotReadIsNotDecidedAndSaysNothing) {
  Files files = twoSpecs();
  files["spec/design/rule.ds"] =
      "package driftspec {\n"
      "  module check {\n"
      "    rule nothing-holds-a-finding {\n"
      "      title: no checker owns a finding\n"
      "      for class c in driftspec@check\n"
      "      never m in c, m refs f, f in driftcore@finding\n"
      "    }\n"
      "  }\n"
      "}\n";
  const auto codes = [&](const Workspace& w) {
    std::vector<std::string> out;
    for (const auto& f : w.model().findings()) out.push_back(f.code);
    return out;
  };
  const Workspace both = Workspace::madeFor(metamodel, files, Output::Model, "", 1, "", "", {"spec/design", "core/design"});
  EXPECT_EQ(codes(both), (std::vector<std::string>{"E-RULE-BROKEN"}));  // read, the rule is decided: the checker's field breaks it
  files.erase("core/design/core.ds");
  const Workspace alone = Workspace::madeFor(metamodel, files, Output::Model, "", 1, "", "", {"spec/design"});
  EXPECT_TRUE(codes(alone).empty());  // not read: no E-RULE-UNKNOWN
  files["spec/design/rule.ds"].replace(files["spec/design/rule.ds"].find("driftcore@finding"), 17, "driftspec@nowhere");
  const Workspace local = Workspace::madeFor(metamodel, files, Output::Model, "", 1, "", "", {"spec/design"});
  EXPECT_EQ(codes(local), (std::vector<std::string>{"E-RULE-UNKNOWN"}));  // a scope of the spec read that is missing is said
}

TEST_F(TestWorkspaceSpecs, ACallIntoASpecNotReadLeavesItsFailuresUnknown) {
  // run says it may fail with Broken; its only call goes into driftcore, which is not read
  const std::string calling = "      -> found.check() -> ok\n";
  const std::string design = std::string("package driftspec {\n") +
                             "  module check {\n"
                             "    class Runner {\n"
                             "      - refs found: driftcore@finding::Finding\n"
                             "      - refs local: driftspec@check::Local\n"
                             "      + run() -> bool fails Broken\n"
                             "    }\n"
                             "    class Local {\n"
                             "      + check() -> bool\n"
                             "    }\n"
                             "    sequence Runner::run {\n" +
                             calling +
                             "      return ok\n"
                             "    }\n"
                             "  }\n"
                             "}\n";
  const auto unreached = [&](const std::string& text) {
    const Workspace w = Workspace::madeFor(metamodel, {{"spec/design/run.ds", text}}, Output::Model, "", 1, "", "", {"spec/design"});
    int n = 0;
    for (const auto& f : w.model().findings()) n += f.code == "W-FAILURE-UNREACHED";
    return n;
  };
  EXPECT_EQ(unreached(design), 0);  // what found.check() fails with is not known
  std::string local = design;
  local.replace(local.find(calling), calling.size(), "      -> local.check() -> ok\n");
  EXPECT_EQ(unreached(local), 1);  // a call the spec read declares, failing with nothing: Broken is unreached
}

TEST_F(TestWorkspaceSpecs, WhatACallIntoASpecNotReadFailsWithIsUnknownUpTheWholeChainOfCalls) {
  // run may fail with Broken; it calls step, a local operation, and only step calls into driftcore
  const std::string deep = "      -> found.check() -> ok\n";
  const std::string design = std::string("package driftspec {\n") +
                             "  module check {\n"
                             "    class Runner {\n"
                             "      - refs local: driftspec@check::Local\n"
                             "      + run() -> bool fails Broken\n"
                             "    }\n"
                             "    class Local {\n"
                             "      - refs found: driftcore@finding::Finding\n"
                             "      + step() -> bool\n"
                             "    }\n"
                             "    sequence Runner::run {\n"
                             "      -> local.step() -> ok\n"
                             "      return ok\n"
                             "    }\n"
                             "    sequence Local::step {\n" +
                             deep +
                             "      return ok\n"
                             "    }\n"
                             "  }\n"
                             "}\n";
  const auto unreached = [&](const std::string& text) {
    const Workspace w = Workspace::madeFor(metamodel, {{"spec/design/run.ds", text}}, Output::Model, "", 1, "", "", {"spec/design"});
    int n = 0;
    for (const auto& f : w.model().findings()) n += f.code == "W-FAILURE-UNREACHED";
    return n;
  };
  EXPECT_EQ(unreached(design), 0);  // two calls up from driftcore, what run may fail with is still not known
  std::string local = design;
  local.replace(local.find(deep), deep.size(), "");
  EXPECT_EQ(unreached(local), 1);  // step calls nothing: Broken is unreached
}

TEST_F(TestWorkspaceSpecs, AHandlerAroundACallIntoASpecNotReadIsNotSaidToHandleNothing) {
  const std::string calling = "        -> found.check() -> ok\n";
  const std::string design = std::string("package driftspec {\n") +
                             "  module check {\n"
                             "    class Runner {\n"
                             "      - refs found: driftcore@finding::Finding\n"
                             "      - refs local: driftspec@check::Local\n"
                             "      + run() -> bool\n"
                             "    }\n"
                             "    class Local {\n"
                             "      + check() -> bool fails nothing\n"  // says how it fails: with nothing

                             "    }\n"
                             "    sequence Runner::run {\n"
                             "      attempt {\n" +
                             calling +
                             "      } on Broken {\n"
                             "        return false\n"
                             "      }\n"
                             "      return true\n"
                             "    }\n"
                             "  }\n"
                             "}\n";
  const auto unreached = [&](const std::string& text) {
    const Workspace w = Workspace::madeFor(metamodel, {{"spec/design/run.ds", text}}, Output::Model, "", 1, "", "", {"spec/design"});
    int n = 0;
    for (const auto& f : w.model().findings()) n += f.code == "W-HANDLER-UNREACHED";
    return n;
  };
  EXPECT_EQ(unreached(design), 0);  // driftcore's check may fail with Broken, for all anyone here can tell
  std::string local = design;
  local.replace(local.find(calling), calling.size(), "        -> local.check() -> ok\n");
  EXPECT_EQ(unreached(local), 1);  // a local call that fails with nothing: the handler handles nothing
}

// @verifies VER-00908-1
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
