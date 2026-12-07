#include <gtest/gtest.h>

#include <memory>
#include <utility>

#include "drift/ds/model/Derived.hpp"

namespace {

/// What readers derive from a model, kept by key (DS-926): found until forgotten, and never carried by a copy, a move
/// or an assignment, since what was derived refers to the model it was derived from.
class TestDerived : public ::testing::Test {
 protected:
  drift::ds::model::Derived derived;
  const std::shared_ptr<const int> seven = std::make_shared<const int>(7);
};

TEST_F(TestDerived, WhatIsKeptIsFoundUnderItsKeyUntilForgotten) {
  EXPECT_EQ(derived.find("reader"), nullptr);
  derived.keep("reader", seven);
  EXPECT_EQ(derived.find("reader"), seven);
  EXPECT_EQ(derived.find("another"), nullptr);
  derived.forget();
  EXPECT_EQ(derived.find("reader"), nullptr);
}

TEST_F(TestDerived, ACopyOrAMoveStartsWithNothing) {
  derived.keep("reader", seven);
  const drift::ds::model::Derived copy(derived);
  EXPECT_EQ(copy.find("reader"), nullptr);
  drift::ds::model::Derived moved(std::move(derived));
  EXPECT_EQ(moved.find("reader"), nullptr);
}

TEST_F(TestDerived, AnAssignmentDropsWhatWasKept) {
  derived.keep("reader", seven);
  const drift::ds::model::Derived other;
  derived = other;
  EXPECT_EQ(derived.find("reader"), nullptr);
  derived.keep("reader", seven);
  derived = drift::ds::model::Derived();
  EXPECT_EQ(derived.find("reader"), nullptr);
}

}  // namespace
