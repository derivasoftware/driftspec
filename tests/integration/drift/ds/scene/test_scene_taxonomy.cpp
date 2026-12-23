// @verifies VER-00085-1
#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "CoreBoxes.hpp"
#include "drift/core/emit/JsonSink.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/core/viewer/Assets.hpp"
#include "drift/core/viewer/ViewerPage.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/scene/ModelIdentities.hpp"
#include "drift/ds/scene/Scene.hpp"

namespace {

/// The taxonomy shapes the scene (REQ-00076-1) and the viewer lights relations up instead of
/// drawing them (REQ-00072-2), over examples/hola: Formal and Casual realise the interface
/// Style inside core; Console (app) and Response (server) inherit the abstract Channel.
class TestSceneOfTheTaxonomy : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::scene::SceneDocument doc;
  std::map<std::string, const drift::core::scene::Node*> byId;

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_EXAMPLES_DIR) + "/hola")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    doc = drift::ds::scene::Scene(model, metamodel).build();
    for (size_t i = 0; i < doc.nodes.size(); ++i) byId[doc.nodes[i].id] = &doc.nodes[i];
  }

  const drift::core::scene::Node& at(const std::string& id) const {
    const auto it = byId.find(id);
    if (it == byId.end()) throw std::runtime_error("no node " + id);
    return *it->second;
  }

  std::string kindOf(const std::string& from, const std::string& to) const {
    for (const auto& l : doc.links)
      if (l.from == from && l.to == to && (l.kind == "inherits" || l.kind == "realises")) return l.kind;
    return "";
  }

  // a base above the row of its heirs, centred over it, in one variant
  static void baseOverItsHeirs(const drift::core::layout::Box& base, const std::vector<drift::core::layout::Box>& heirs) {
    double left = heirs.front().x, right = heirs.front().x + heirs.front().w;
    for (const auto& h : heirs) {
      EXPECT_GT(h.y, base.y + base.h);         // below the base, with room for the trunk
      EXPECT_DOUBLE_EQ(h.y, heirs.front().y);  // in one row
      left = std::min(left, h.x);
      right = std::max(right, h.x + h.w);
    }
    EXPECT_NEAR(base.x + base.w / 2, (left + right) / 2, 0.5);  // centred over the row
  }
};

TEST_F(TestSceneOfTheTaxonomy, HeirsSitInARowBelowTheirBaseCentredOverThem) {
  const drift::ds::testing::CoreBoxes placed(doc);  // as driftcore places the scene (DS-1348)
  const std::string style = "hola@core::Style", formal = "hola@core::Formal", casual = "hola@core::Casual";
  baseOverItsHeirs(placed.full(style), {placed.full(formal), placed.full(casual)});
  ASSERT_TRUE(placed.hasLean(style) && placed.hasLean(formal) && placed.hasLean(casual));
  baseOverItsHeirs(placed.lean(style), {placed.lean(formal), placed.lean(casual)});
  EXPECT_EQ(at(formal).parent, "hola@core");  // the tree only groups: the heirs stay children of their module
}

TEST_F(TestSceneOfTheTaxonomy, AbstractIsTheStereotypeTheCheckerDerives) {
  EXPECT_EQ(at("hola@core::Style").stereotype, "abstract");  // every method abstract (DS-301)
  EXPECT_EQ(at("hola@core::Channel").stereotype, "abstract");
  EXPECT_EQ(at("hola@core::Greeter").stereotype, "class");
  EXPECT_EQ(at("hola@core::Locale").stereotype, "dataclass");
}

// @verifies VER-00080-2
TEST_F(TestSceneOfTheTaxonomy, AClassThatInheritsIsDrawnInheritingWhateverItsBase) {
  // a base whose methods are all abstract is an abstract class: inheriting from it is inheritance (DS-301)
  EXPECT_EQ(kindOf("hola@core::Formal", "hola@core::Style"), "inherits");
  EXPECT_EQ(kindOf("hola@core::Casual", "hola@core::Style"), "inherits");
  EXPECT_EQ(kindOf("hola@app::Console", "hola@core::Channel"), "inherits");
  EXPECT_EQ(kindOf("hola@server::Response", "hola@core::Channel"), "inherits");
}

TEST_F(TestSceneOfTheTaxonomy, TheModuleThatHoldsTheBasesComesBeforeTheModulesThatInherit) {
  // placed before them: the document gives the modules in the order they are read, the placer orders them (REQ-01730-2)
  const drift::ds::testing::CoreBoxes placed(doc);
  const auto& core = placed.full("hola@core");
  for (const auto* heir : {&placed.full("hola@app"), &placed.full("hola@server")})
    EXPECT_TRUE(heir->y > core.y || (heir->y == core.y && heir->x > core.x));  // read after it
}

TEST_F(TestSceneOfTheTaxonomy, AHeaderThatNamesABaseInAnotherModuleIsWideEnoughForIt) {
  // Console ◁ Channel: the box counts the base's name as part of its title
  const drift::ds::testing::CoreBoxes placed(doc);
  const auto& console = placed.full("hola@app::Console");
  const auto& plain = placed.full("hola@app::main");
  EXPECT_GT(console.w, plain.w);
}

// @verifies VER-00080-2
// @verifies VER-00084-9
// @verifies VER-00086-1
TEST_F(TestSceneOfTheTaxonomy, TheViewerLightsRelationsUpAndDocksItsPanels) {
  drift::core::emit::JsonSink sink(false, true);  // lent as a door lends it, checked (DS-397)
  const std::string page = drift::core::viewer::ViewerPage(drift::ds::scene::ModelIdentities::shared())
                               .write(drift::ds::scene::Scene(model, metamodel).build(), {"hola"}, sink);
  // only inheritance is drawn at rest; the rest of the relations light up in their colour, as the core's layer says
  // (DS-1337): its draw is the reader's default, and the light of each kind a token of the palette
  const auto at = page.find("const VIEWER='") + std::string("const VIEWER='").size();
  const std::string code =
      drift::core::format::common::Packing::unpack(page.substr(at, page.find('\'', at) - at));  // the viewer travels packed
  EXPECT_NE(code.find("const atRest=k=>kindDraw(k)==='arrow';"), std::string::npos);
  const std::string core = drift::core::viewer::Assets::coreStyle();
  EXPECT_NE(core.find("link inherits: dash none, head triangle, color rule, draw arrow"), std::string::npos);
  EXPECT_NE(core.find("link owns: dash none, head none, tail diamond, color rule, draw touch"), std::string::npos);
  for (const char* colour : {"--light-owns", "--light-refs", "--light-shares", "--light-uses", "--light-consumes", "--light-calls"})
    EXPECT_NE(page.find(colour), std::string::npos) << colour;
  // the card docks on the right at the width the reader left it, the tour plays beside the drawing, and on a phone the
  // tour hides the card (DS-1162)
  const auto from = page.find("const STYLE='") + std::string("const STYLE='").size();
  const std::string style =
      drift::core::format::common::Packing::unpack(page.substr(from, page.find('\'', from) - from));  // the styles travel packed
  EXPECT_NE(style.find("body.carded .stage{right:var(--cw,380px)}"), std::string::npos);
  EXPECT_NE(style.find(".tour{position:fixed;left:0;right:0;bottom:0"), std::string::npos);
  EXPECT_NE(style.find("body.carded.touring .tour{right:var(--cw,380px)}"), std::string::npos);
  EXPECT_NE(style.find("body.carded.touring .card{display:none}"), std::string::npos);
  EXPECT_NE(page.find("<html lang=\"en\">"), std::string::npos);  // the viewer speaks English
}

}  // namespace
