#include <gtest/gtest.h>

#include <string>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// How an identity is written, asked rather than copied (REQ-00107-2): the behaviour a message or a frame lies in is
/// the sequence it is in, whatever the boxes around are named (DS-1000: a module may be named sequence).
class TestBehaviourOfANamedBox : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto file = parser.parseText("s.ds",
                                       "package lab {\n  module genes {\n    module sequence {\n"
                                       "      function b12_dose(x: int) -> int\n      function f1_cross(x: int) -> int\n"
                                       "      sequence b12_dose {\n        -> f1_cross(x)\n      }\n"
                                       "      sequence f1_cross {\n        -> b12_dose(x)\n      }\n      module strand {\n"
                                       "        function fold(x: int) -> int\n        function sequence(x: int) -> int\n"
                                       "        function sequence_of(x: int) -> int\n"
                                       "        sequence fold / observed {\n          -> sequence(x)\n          alt [x] some / some {\n"
                                       "            -> sequence_of(x)\n          }\n        }\n"
                                       "        sequence sequence {\n          -> fold(x)\n        }\n"
                                       "        sequence sequence_of {\n          -> fold(x)\n        }\n      }\n    }\n  }\n}\n");
    ASSERT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
    binder.bind(file);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  /// The sequence an entity lies in, by containment: its scopes up to the first sequence.
  std::string sequenceAround(const drift::ds::model::Entity& e) const {
    for (const drift::ds::model::Entity* at = model.find(e.scope); at; at = model.find(at->scope))
      if (at->kind == drift::ds::model::Kind::Sequence) return at->id;
    return "";
  }
};

// @verifies VER-01300-1
TEST_F(TestBehaviourOfANamedBox, AMessageLiesInItsSequenceWhateverTheBoxesAroundAreNamed) {
  using drift::ds::api::Identity;
  int asked = 0;
  for (const auto& pair : model.entities()) {
    const drift::ds::model::Entity& e = pair.second;
    if (e.kind != drift::ds::model::Kind::Message && e.kind != drift::ds::model::Kind::Frame) continue;
    const std::string sequence = sequenceAround(e);
    ASSERT_FALSE(sequence.empty()) << e.id;
    EXPECT_EQ(Identity::behaviourOf(e.id), sequence) << e.id;
    const drift::ds::model::Entity* seq = model.find(sequence);
    ASSERT_NE(seq, nullptr);
    EXPECT_EQ(Identity::subjectOf(e.id), Identity::subjectOf(sequence)) << e.id;
    ++asked;
  }
  EXPECT_EQ(asked, 8);  // a message and a frame's in fold's scenario, and one message in each of the other four
  const std::string observed = "lab@genes::sequence::strand::fold::sequence/observed";
  EXPECT_EQ(Identity::behaviourOf(observed + "::m0"), observed);
  EXPECT_EQ(Identity::subjectOf(observed + "::m0"), "lab@genes::sequence::strand::fold");
  EXPECT_EQ(Identity::scenarioOf(observed + "::m0"), "observed");
  // a function whose name starts like a message, a frame or a branch (b12_dose, f1_cross) is no part of one
  EXPECT_TRUE(Identity::behaviourOf("lab@genes::sequence::b12_dose").empty());
  EXPECT_EQ(Identity::subjectOf("lab@genes::sequence::f1_cross::sequence::m0"), "lab@genes::sequence::f1_cross");
  // a function named sequence keeps its behaviour, and so does one whose name starts with it
  EXPECT_EQ(Identity::subjectOf("lab@genes::sequence::strand::sequence::sequence::m0"), "lab@genes::sequence::strand::sequence");
  EXPECT_EQ(Identity::behaviourOf("lab@genes::sequence::strand::sequence_of::sequence::m0"),
            "lab@genes::sequence::strand::sequence_of::sequence");
}

}  // namespace
