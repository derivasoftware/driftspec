// @verifies VER-01402-1
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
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

/// A ref (DDEV-1701), over tests/corpus/refs: another story told here closed, over the lifelines it names.
class TestRefs : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/refs")) {
      ASSERT_FALSE(f.hasSyntaxErrors) << f.path << ": " << f.errorDetail;
      binder.bind(f);
    }
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  std::vector<std::string> said(const std::string& code) const {
    std::vector<std::string> out;
    for (const auto& f : model.findings())
      if (f.code == code) out.push_back(f.message.substr(0, f.message.find(" when")));
    return out;
  }

  nlohmann::json paid() const {
    return nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:SEQ_Paid"));
  }
};

TEST_F(TestRefs, ARefIsAFrameThatExpandsToTheStoryItNames) {
  const drift::ds::model::Entity* ref = model.find("REQ-00002-1::sequence::f0");
  ASSERT_NE(ref, nullptr);
  EXPECT_EQ(ref->kind, drift::ds::model::Kind::Frame);
  EXPECT_EQ(ref->field("kind"), "ref");
  EXPECT_EQ(ref->field("over"), "sales, warehouse");
  bool expands = false;
  for (const auto& r : model.index().from(ref->id)) expands = expands || (r.kind == "expands-to" && r.to == "REQ-00001-1::sequence/quick");
  EXPECT_TRUE(expands);
  for (const auto& r : model.index().from(ref->id)) EXPECT_NE(r.kind, "contains");  // it holds no step
}

TEST_F(TestRefs, ARefStandsOnARowOfItsOwnOverTheLifelinesItNames) {
  const nlohmann::json ir = paid();
  std::vector<int> messageRows;
  for (const auto& e : ir["edges"]) messageRows.push_back(e.value("order", -1));
  std::vector<std::vector<std::string>> over;
  for (const auto& n : ir["nodes"]) {
    if (n.value("classifier", "") != "ref") continue;
    EXPECT_EQ(n["span"][0], n["span"][1]);
    EXPECT_EQ(std::count(messageRows.begin(), messageRows.end(), n["span"][0].get<int>()), 0);  // no message on its row
    EXPECT_EQ(n.value("label", ""), "REQ-00001-1 / quick");
    over.push_back(n["over"].get<std::vector<std::string>>());
  }
  // a box by its lifeline; the test, which nobody designs, by the lifeline it sends from
  EXPECT_EQ(over, (std::vector<std::vector<std::string>>{{"shop@sales", "shop@warehouse"}, {"REQ-00002-1::sequence::test", "shop@sales"}}));
}

TEST_F(TestRefs, AFrameRoundARefHoldsIt) {
  const nlohmann::json ir = paid();
  std::vector<std::string> frames;
  std::pair<int, int> opt{-1, -1}, held{-1, -1};
  for (const auto& n : ir["nodes"]) {
    if (n.value("kind", "") != "frame") continue;
    frames.push_back(n.value("classifier", ""));
    if (n.value("classifier", "") == "opt") opt = {n["span"][0], n["span"][1]};
    if (n.value("id", "") == "REQ-00002-1::sequence::f2") held = {n["span"][0], n["span"][1]};
  }
  EXPECT_EQ(frames, (std::vector<std::string>{"opt", "ref", "ref"}));  // of two frames on the same rows, the later is inside
  EXPECT_EQ(opt, held);
}

TEST_F(TestRefs, AStoryNobodyTellsOrANameTheSequenceDoesNotKnowIsSaid) {
  const std::vector<std::string> refs = said("E-REF-UNKNOWN");
  EXPECT_EQ(std::count(refs.begin(), refs.end(), "REQ-00003-1 refers to REQ-00009-1, a story nobody tells"), 1);
  EXPECT_EQ(std::count(refs.begin(), refs.end(), "REQ-00003-1 stands a ref over till, a name it neither knows nor writes"), 1);
  EXPECT_EQ(model.findings().size(), 4U);  // the four the corpus marks: a ref's scenario is its story's, not a path of its own
}

TEST_F(TestRefs, ARefStandsForARequirementsStoryOnlyNotAnotherBehaviourNorItself) {
  const std::vector<std::string> refs = said("E-REF-UNKNOWN");
  // take's behaviour has the subject take and no scenario, as the ref writes it: it is still no story (DDEV-1707)
  EXPECT_EQ(std::count(refs.begin(), refs.end(),
                       "REQ-00003-1 refers to take, which tells no requirement: a ref stands for a requirement's story"),
            1);
  EXPECT_EQ(std::count(refs.begin(), refs.end(), "REQ-00003-1 refers to REQ-00003-1, itself: a story does not stand for itself"), 1);
  for (const auto& pair : model.entities())
    if (pair.second.kind == drift::ds::model::Kind::Frame && pair.second.field("story") == "take")
      for (const auto& r : model.index().from(pair.second.id)) EXPECT_NE(r.kind, "expands-to");
}

}  // namespace
