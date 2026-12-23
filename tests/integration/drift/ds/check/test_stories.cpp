// @verifies VER-01401-2
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "IrJson.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/IrExport.hpp"

namespace {

/// A requirement's story (DDEV-1700), over tests/corpus/stories: a sequence whose subject is the requirement it
/// tells, told from outside between the boxes of the design.
class TestStories : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  const std::string story = "REQ-00001-1::sequence";  // its identity follows the requirement it tells

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/stories")) {
      ASSERT_FALSE(f.hasSyntaxErrors) << f.path << ": " << f.errorDetail;
      binder.bind(f);
    }
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  std::vector<std::string> said(const std::string& code) const {
    std::vector<std::string> out;
    for (const auto& f : model.findings())
      if (f.code == code) out.push_back(f.message);
    return out;
  }

  /// What the story's calls are bound to, in the order written.
  std::vector<std::string> called() const {
    std::vector<std::string> out;
    for (const auto& pair : model.entities()) {
      const drift::ds::model::Entity& m = pair.second;
      if (m.kind != drift::ds::model::Kind::Message || m.id.rfind(story, 0) != 0) continue;
      for (const auto& r : model.index().from(m.id))
        if (r.kind == "calls") out.push_back(m.field("op") + " " + r.to);
    }
    return out;
  }
};

TEST_F(TestStories, AStoryIsTheBehaviourOfTheRequirementItTells) {
  bool told = false;
  for (const auto& r : model.index().from(story)) told = told || (r.kind == "behaviour-of" && r.to == "REQ-00001-1");
  EXPECT_TRUE(told);
  EXPECT_TRUE(said("E-RELATION-KIND").empty());
}

TEST_F(TestStories, EachCallOfAStoryIsBoundToTheFunctionOrMethodAPathInsideABoxNames) {
  const std::vector<std::string> calls = called();
  const std::set<std::string> bound(calls.begin(), calls.end());
  EXPECT_TRUE(bound.count("desk::sell shop@sales@desk::sell"));
  EXPECT_TRUE(bound.count("stock::take shop@warehouse@stock::take"));                  // a function of a module in the box
  EXPECT_TRUE(bound.count("stock::Shelf::count shop@warehouse@stock::Shelf::count"));  // a method of a class in it
  EXPECT_TRUE(bound.count("count shop@warehouse@stock::Shelf::count"));                // on a local typed against the workspace
  EXPECT_EQ(said("W-MESSAGE-NO-OPERATION"), std::vector<std::string>{});
}

TEST_F(TestStories, AStoryOfARequirementDeclaredOutsideTheDesignIsBoundAndCheckedToo) {
  const drift::ds::model::Entity* outside = model.find("REQ-00002-1");
  ASSERT_NE(outside, nullptr);
  EXPECT_TRUE(outside->expected);  // only named by @requirement, as argos's requirements are
  bool bound = false;
  for (const auto& pair : model.entities()) {
    const drift::ds::model::Entity& m = pair.second;
    if (m.kind != drift::ds::model::Kind::Message || m.id.find("REQ-00002-1::sequence") == std::string::npos) continue;
    for (const auto& r : model.index().from(m.id)) bound = bound || (r.kind == "calls" && r.to == "shop@sales@desk::sell");
  }
  EXPECT_TRUE(bound);
}

TEST_F(TestStories, AUseCaseAtTheBoxesReachesOnlyWhatABoxOffersNotAPathInsideIt) {
  bool bound = false, seen = false;
  for (const auto& pair : model.entities()) {
    const drift::ds::model::Entity& m = pair.second;
    if (m.kind != drift::ds::model::Kind::Message || m.id.rfind("UC-00001-1::sequence", 0) != 0) continue;
    seen = true;
    for (const auto& r : model.index().from(m.id)) bound = bound || r.kind == "calls";
  }
  EXPECT_TRUE(seen);
  EXPECT_FALSE(bound);  // the same message bound in a story (EachCallOfAStoryIsBoundToTheFunctionOrMethodAPathInsideABoxNames)
}

TEST_F(TestStories, EachCallOfAStoryIsCheckedAgainstWhatItCrosses) {
  EXPECT_EQ(said("E-MSG-ARITY"), (std::vector<std::string>{"shop@warehouse@stock::take takes 1 parameter, 2 given"}));
}

TEST_F(TestStories, AMessageOfAStoryThatNamesNoSenderIsAnError) {
  ASSERT_EQ(said("E-STORY-NO-SENDER").size(), 1U);
  EXPECT_NE(said("E-STORY-NO-SENDER")[0].find("from nobody"), std::string::npos);
}

TEST_F(TestStories, AStoryPromisesNoFailureOfItsOwn) {
  EXPECT_EQ(model.find("REQ-00001-1")->field("escapes"), "");  // SoldOut, which take fails with, escapes no operation
  EXPECT_TRUE(said("W-FIELD-UNKNOWN").empty());
  EXPECT_EQ(model.findings().size(), 4U);  // the four the corpus marks, and no failure or scenario of an operation
}

TEST_F(TestStories, ASequenceDiagramDrawsAStoryFromItsTestBetweenTheBoxesWithNoSelf) {
  const auto ir = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:SEQ_Sale"));
  std::vector<std::string> lifelines;
  for (const auto& n : ir["nodes"])
    if (n.value("kind", "") == "lifeline") lifelines.push_back(n.value("label", "") + "|" + n.value("classifier", ""));
  // the test stands outside; the caller a sender-less message falls back to is drawn only for it
  EXPECT_EQ(lifelines, (std::vector<std::string>{"caller|actor", "test|actor", "sales|package", "warehouse|package"}));
}

TEST_F(TestStories, AMessageOfAStoryToNoBoxIsAnErrorEvenWhenItsRequirementIsDeclaredOutside) {
  ASSERT_TRUE(model.find("REQ-00002-1")->expected);  // declared only by @requirement, as argos's are: nothing to call on it
  const auto said_ = said("E-STORY-NO-RECEIVER");
  ASSERT_EQ(said_.size(), 1U);
  EXPECT_NE(said_[0].find("desk::sell to no box"), std::string::npos);
  for (const auto& pair : model.entities()) {  // and it binds to nothing: no call, no participant it was typed as
    const drift::ds::model::Entity& m = pair.second;
    if (m.kind != drift::ds::model::Kind::Message || m.id.find("REQ-00002-1::sequence/nobox") == std::string::npos) continue;
    EXPECT_EQ(m.field("type"), "");
    for (const auto& r : model.index().from(m.id)) EXPECT_NE(r.kind, "calls");
  }
}

TEST_F(TestStories, AStoryWrittenInAPackageIsDrawnWithNoSelfToo) {
  const auto ir = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:SEQ_Outside"));
  std::vector<std::string> lifelines;
  for (const auto& n : ir["nodes"])
    if (n.value("kind", "") == "lifeline") lifelines.push_back(n.value("label", "") + "|" + n.value("classifier", ""));
  // its id is shop@REQ-00002-1::sequence, the requirement's REQ-00002-1: the subject is the one it is bound to (DDEV-1707)
  EXPECT_EQ(lifelines, (std::vector<std::string>{"test|actor", "sales|package"}));
}

/// A story read before the only file citing its requirement (DDEV-1707), over tests/corpus/storyorder.
class TestStoryOrder : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/storyorder")) {
      ASSERT_FALSE(f.hasSyntaxErrors) << f.path << ": " << f.errorDetail;
      binder.bind(f);
    }
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }
};

TEST_F(TestStoryOrder, AStoryReadBeforeItsRequirementIsCitedTellsThatRequirementAndNoClass) {
  for (const auto& pair : model.entities()) EXPECT_NE(pair.second.kind, drift::ds::model::Kind::Class) << pair.first;
  for (const char* req : {"REQ-00001-1", "SREQ-00001-1"}) {  // cited after it, or nowhere
    const drift::ds::model::Entity* r = model.find(req);
    ASSERT_NE(r, nullptr) << req;
    EXPECT_EQ(r->kind, drift::ds::model::Kind::Requirement) << req;
  }
  bool satisfied = false;
  for (const auto& r : model.index().from("shop@desk")) satisfied = satisfied || (r.kind == "satisfies" && r.to == "REQ-00001-1");
  EXPECT_TRUE(satisfied);
  std::size_t calls = 0;  // and each story's call binds
  for (const auto& rel : model.index().ofKind("calls")) calls += rel.to == "shop@desk::sell";
  EXPECT_EQ(calls, 2U);
}

}  // namespace
