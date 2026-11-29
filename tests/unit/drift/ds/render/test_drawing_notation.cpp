#include <gtest/gtest.h>

#include "drift/ds/render/DrawingNotation.hpp"

namespace {

using drift::core::render::EdgeTip;
using Shape = drift::core::render::Notation::Shape;

/// DriftSpec's notation for driftcore (DS-613): its node kinds' shapes and its edge kinds' tips, as ds draws them.
TEST(TestDrawingNotation, ItShapesEachNodeKindAndTipsEachEdgeKind) {
  const drift::ds::render::DrawingNotation drawing;
  const auto& n = drawing.notation();
  EXPECT_EQ(n.shapeOf("state"), Shape::capsule);
  EXPECT_EQ(n.shapeOf("initial"), Shape::start);
  EXPECT_EQ(n.shapeOf("final"), Shape::end);
  EXPECT_EQ(n.shapeOf("lifeline"), Shape::lane);
  EXPECT_EQ(n.shapeOf("note"), Shape::note);
  EXPECT_EQ(n.edgeOf("composition").svg, EdgeTip::diamondFilled);
  EXPECT_TRUE(n.edgeOf("composition").atSource);
  EXPECT_TRUE(n.edgeOf("realization").dashed);
  EXPECT_EQ(n.edgeOf("attachment").svg, EdgeTip::none);
}

}  // namespace
