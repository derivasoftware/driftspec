#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/ds/check/DistinctAnswers.hpp"

namespace {

using Bindings = std::vector<const std::string*>;

/// What a solve has answered, told apart by some slots of a binding (REQ-00720-1).
class TestDistinctAnswers : public ::testing::Test {
 protected:
  const std::string a = "a", b = "b", c = "c";
  drift::ds::check::DistinctAnswers answers{{0, 2}};  // the first and the third slot tell answers apart
};

TEST_F(TestDistinctAnswers, AnAnswerIsKeptOnceWhateverItsOtherSlotsHold) {
  EXPECT_TRUE(answers.keep(Bindings{&a, &b, &c}));
  EXPECT_FALSE(answers.keep(Bindings{&a, &c, &c}));
  EXPECT_TRUE(answers.keep(Bindings{&b, &b, &c}));
}

TEST_F(TestDistinctAnswers, ABindingIsAnsweredOnceItsSlotsAreBoundAndKept) {
  EXPECT_FALSE(answers.answered(Bindings{&a, nullptr, &c}));
  answers.keep(Bindings{&a, &b, &c});
  EXPECT_TRUE(answers.answered(Bindings{&a, nullptr, &c}));
  EXPECT_FALSE(answers.answered(Bindings{&a, &b, nullptr}));
  EXPECT_FALSE(answers.answered(Bindings{&b, &b, &c}));
}

TEST_F(TestDistinctAnswers, OnlyTheSlotsThatTellAnswersApartMustBeBound) {
  EXPECT_TRUE(answers.bound(Bindings{&a, nullptr, &c}));
  EXPECT_FALSE(answers.bound(Bindings{&a, &b, nullptr}));
}

}  // namespace
