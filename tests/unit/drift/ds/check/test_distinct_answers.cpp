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

TEST_F(TestDistinctAnswers, TheKeptAnswersAreReadWhereTheyAreKeptInTheOrderTheyCame) {
  answers.keep(Bindings{&b, &a, &c});
  answers.keep(Bindings{&a, &c, &c});
  answers.keep(Bindings{&b, &c, &c});  // the first answer's slots again: not kept twice
  ASSERT_EQ(answers.size(), 2u);
  EXPECT_EQ(answers.row(0)[0], &b);
  EXPECT_EQ(answers.row(0)[1], &c);
  EXPECT_EQ(answers.row(1)[0], &a);
  EXPECT_EQ(answers.row(1)[1], &c);
}

TEST_F(TestDistinctAnswers, ManyAnswersAreEachKeptOnceAsTheTableGrows) {
  std::vector<std::string> texts(300);
  for (std::size_t i = 0; i < texts.size(); ++i) texts[i] = std::to_string(i);
  for (const auto& x : texts)
    for (const auto& z : texts) EXPECT_TRUE(answers.keep(Bindings{&x, nullptr, &z}));
  for (const auto& x : texts) EXPECT_FALSE(answers.keep(Bindings{&x, &a, &texts[7]}));
  EXPECT_EQ(answers.size(), texts.size() * texts.size());
  EXPECT_TRUE(answers.answered(Bindings{&texts[299], nullptr, &texts[0]}));
  EXPECT_FALSE(answers.answered(Bindings{&a, nullptr, &texts[0]}));
}

TEST_F(TestDistinctAnswers, OnlyTheSlotsThatTellAnswersApartMustBeBound) {
  EXPECT_TRUE(answers.bound(Bindings{&a, nullptr, &c}));
  EXPECT_FALSE(answers.bound(Bindings{&a, &b, nullptr}));
}

}  // namespace
