#include <gtest/gtest.h>

#include <memory>

#include "drift/ds/export/HintsFactory.hpp"

namespace {

/// ds's ladder hints made by the factory (DS-1082): knowing nothing yet, a key is its own name and has no lineage,
/// and a kind is related to itself.
TEST(TestHintsFactory, MakesDsHintsThatKnowNothingYet) {
  const std::unique_ptr<drift::ds::exporter::ILearntHints> hints = drift::ds::exporter::HintsFactory::of();
  ASSERT_NE(hints, nullptr);
  EXPECT_EQ(hints->asked().name("shop@store::Cart", "class"), "shop@store::Cart");
  EXPECT_EQ(hints->asked().lineage("shop@store::Cart", "class"), "");
  EXPECT_TRUE(hints->asked().related("class", "class"));
}

}  // namespace
