#include <gtest/gtest.h>

#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/query/LooseNames.hpp"

namespace {

TEST(TestLooseNames, AModelThatHoldsNothingHasNoLooseName) {
  const drift::ds::model::Metamodel metamodel;
  const drift::ds::model::Model model{metamodel};
  EXPECT_TRUE(drift::ds::query::LooseNames(model).all().empty());
}

}  // namespace
