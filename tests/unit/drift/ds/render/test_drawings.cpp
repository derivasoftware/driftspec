#include <gtest/gtest.h>

#include <string>

#include "drift/core/theme/Theme.hpp"
#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/render/Drawings.hpp"
#include "drift/ds/render/Look.hpp"

namespace {

const char* const kDesign =
    "package p {\n"
    "  module m {\n"
    "    class A {\n"
    "      + run() -> none\n"
    "    }\n"
    "  }\n"
    "}\n"
    "diagram CL_P {\n"
    "  kind: class\n"
    "  include: p@*\n"
    "}\n"
    "diagram WALK_P {\n"
    "  kind: walkthrough\n"
    "  step A {\n"
    "    show: CL_P\n"
    "    text: A.\n"
    "  }\n"
    "}\n";

/// The one path from a diagram to its svg (DS-470): every diagram but a walkthrough, each drawn as it is drawn alone,
/// and nothing for a name that is no diagram.
TEST(TestDrawings, EveryDiagramButAWalkthroughIsDrawnAsItIsDrawnAlone) {
  const drift::ds::model::Metamodel metamodel;
  const drift::ds::render::Look look;
  const drift::core::theme::Theme& theme = look.theme();
  const auto ws = drift::ds::api::Workspace::madeFor(metamodel, {{"p.ds", kDesign}});
  const auto all = drift::ds::render::Drawings::of(ws.model(), metamodel, look);
  ASSERT_EQ(all.size(), 1u);
  EXPECT_EQ(all.at("CL_P"), drift::ds::render::Drawings::svg(ws.model(), metamodel, look, "CL_P", 0));
  EXPECT_EQ(all.at("CL_P").rfind("<svg", 0), 0u);
  EXPECT_EQ(drift::ds::render::Drawings::svg(ws.model(), metamodel, look, "CL_None", 0), "");
}

}  // namespace
