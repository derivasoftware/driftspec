// @verifies VER-01730-2
#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "DsPlacement.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/core/scene/Placer.hpp"
#include "drift/ds/api/Api.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Selection.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/scene/Scene.hpp"

namespace {

/// The scene gives each box its measures, its children in ds's order of reading and ds's placement profile, and
/// driftcore's placer places every box from them where ds placed it (REQ-01730-2, DS-1346); the scene carries no box
/// of ds's (DS-1348), so ds's placement is the tests' own (DsPlacement).
class TestSceneMeasures : public ::testing::Test {
 protected:
  /// A scene and where ds placed its boxes.
  struct Placed {
    drift::core::scene::SceneDocument doc;
    drift::ds::testing::DsPlacement ds;
  };

  /// The scene of the workspaces in `dirs`, read together as ds render reads one with --with, and ds's boxes.
  static Placed sceneOf(const std::vector<std::string>& dirs) {
    const drift::ds::model::Metamodel metamodel;
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    std::vector<drift::core::parse::ParsedFile> files;
    for (const std::string& dir : dirs)
      for (auto& f : parser.parseDirectory(dir)) files.push_back(std::move(f));
    const drift::ds::api::Api api(metamodel);
    const drift::ds::model::Model model =
        api.checked(api.bound(files, dirs.size() > 1 ? dirs : std::vector<std::string>{}), drift::ds::check::Selection::every());
    return {drift::ds::scene::Scene(model, metamodel).build(), drift::ds::testing::DsPlacement(model, metamodel)};
  }

  /// The scene of a design written as text, and ds's boxes.
  static Placed sceneOf(const std::string& text) {
    const drift::ds::model::Metamodel metamodel;
    drift::ds::model::Model model{metamodel};
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto file = parser.parseText("m.ds", text);
    EXPECT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
    binder.bind(file);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    return {drift::ds::scene::Scene(model, metamodel).build(), drift::ds::testing::DsPlacement(model, metamodel)};
  }

  static ::testing::AssertionResult same(const drift::core::layout::Box& core, const drift::core::layout::Box& ds) {
    const double e = 1e-6;
    if (std::abs(core.x - ds.x) < e && std::abs(core.y - ds.y) < e && std::abs(core.w - ds.w) < e && std::abs(core.h - ds.h) < e)
      return ::testing::AssertionSuccess();
    return ::testing::AssertionFailure() << "the core places it at " << core.x << "," << core.y << " " << core.w << "x" << core.h
                                         << ", ds at " << ds.x << "," << ds.y << " " << ds.w << "x" << ds.h;
  }

  /// Every node placed by the core with every member drawn where ds placed it, and with private members hidden,
  /// following it, where ds placed it then; a node ds leaves out then, the core hides.
  static void placedAsDs(const Placed& scene, bool lean) {
    const drift::core::scene::SceneDocument& doc = scene.doc;
    const std::map<std::string, drift::core::layout::Box>& ds = lean ? scene.ds.lean() : scene.ds.full();
    const drift::core::scene::Placer placer(doc, doc.placement);
    const drift::core::scene::PlacedScene full = placer.place({});
    const drift::core::scene::PlacedScene placed = lean ? placer.place({{"*", "hide-private", "yes"}}, &full.widths) : full;
    ASSERT_EQ(placed.boxes.size(), doc.nodes.size());
    for (std::size_t i = 0; i < doc.nodes.size(); ++i) {
      const drift::core::scene::Node& n = doc.nodes[i];
      const auto at = ds.find(n.id);
      EXPECT_EQ(placed.shown[i], at != ds.end()) << n.id;
      if (placed.shown[i] && at != ds.end()) EXPECT_TRUE(same(placed.boxes[i], at->second)) << n.id;
    }
  }

  static const drift::core::scene::Node* node(const drift::core::scene::SceneDocument& doc, const std::string& id) {
    for (const auto& n : doc.nodes)
      if (n.id == id) return &n;
    return nullptr;
  }

  static std::string design() { return std::string(DRIFTSPEC_SOURCE_DIR) + "/design"; }
};

// the acceptance of DS-1333's proposal: the same box per node, in driftcore's design and in ds's read with it
TEST_F(TestSceneMeasures, TheCorePlacesEveryBoxOfTheDesignWhereDsPlacesIt) {
  const Placed core = sceneOf(std::vector<std::string>{DRIFTCORE_DESIGN_DIR});
  EXPECT_GT(core.doc.nodes.size(), 1000u);
  placedAsDs(core, false);
  const Placed both = sceneOf(std::vector<std::string>{design(), DRIFTCORE_DESIGN_DIR});
  EXPECT_GT(both.doc.nodes.size(), 3000u);
  placedAsDs(both, false);
}

TEST_F(TestSceneMeasures, WithPrivateMembersHiddenTheCorePlacesEveryBoxWhereDsPlacesIt) {
  placedAsDs(sceneOf(std::vector<std::string>{DRIFTCORE_DESIGN_DIR}), true);
  placedAsDs(sceneOf(std::vector<std::string>{design(), DRIFTCORE_DESIGN_DIR}), true);
}

// DS-1333's friction 2: the bases ds writes after a unit's name are no link of the scene, so only ds can measure them
TEST_F(TestSceneMeasures, AUnitsHeadAsksForItsBasesAndIsNotCutWithPrivateMembersHidden) {
  const Placed scene = sceneOf(
      "package p {\n"
      "  module m {\n"
      "    class AFairlyLongNameForABase { + f() -> void }\n"
      "    class AnotherFairlyLongBaseName { + g() -> void }\n"
      "    class Page : AFairlyLongNameForABase, AnotherFairlyLongBaseName {\n"
      "      - aPrivateMemberSoLongThatItWidensTheBoxBeyondWhatTheNameAndItsBasesAskForWhenEveryMemberIsDrawn: int\n"
      "      + h() -> void\n"
      "    }\n"
      "  }\n"
      "}\n");
  const drift::core::scene::SceneDocument& doc = scene.doc;
  const drift::core::scene::Node* page = node(doc, "p@m::Page");
  ASSERT_NE(page, nullptr);
  const drift::core::scene::Node* base = node(doc, "p@m::AFairlyLongNameForABase");
  ASSERT_NE(base, nullptr);
  EXPECT_GT(page->measures.head, base->measures.head);  // its head asks for its bases, a shorter name though it is
  for (const auto& n : doc.nodes)
    if (n.parent == page->id && n.visibility == "+") EXPECT_GT(page->measures.head, n.measures.text) << n.id;
  const drift::core::scene::Placer placer(doc, doc.placement);
  const drift::core::scene::PlacedScene full = placer.place({});
  const drift::core::scene::PlacedScene lean = placer.place({{"*", "hide-private", "yes"}}, &full.widths);
  const std::size_t at = static_cast<std::size_t>(page - doc.nodes.data());
  EXPECT_LT(lean.boxes[at].w, full.boxes[at].w);                                               // the private member made it wider
  EXPECT_DOUBLE_EQ(lean.boxes[at].w, std::min(doc.placement.unit.maxW, page->measures.head));  // its head is not cut
  EXPECT_TRUE(same(lean.boxes[at], scene.ds.lean().at(page->id)));
}

// DS-1333's friction 7: the order is ds's convention, given before anything is sorted by size
TEST_F(TestSceneMeasures, AModulesChildrenComeInTheOrderDsReadsThem) {
  const drift::core::scene::SceneDocument doc = sceneOf(
                                                    "package p {\n"
                                                    "  module m {\n"
                                                    "    class A {\n"
                                                    "      + a1: int\n"
                                                    "      + a2: int\n"
                                                    "      + a3: int\n"
                                                    "    }\n"
                                                    "    - class Bbbbbb { + f() -> void }\n"
                                                    "    function run() -> void\n"
                                                    "    class Cccc { + g() -> void }\n"
                                                    "    + limit: int = 3\n"
                                                    "  }\n"
                                                    "}\n")
                                                    .doc;
  std::vector<std::string> kids;
  for (const auto& n : doc.nodes)
    if (n.parent == "p@m") kids.push_back(n.id);
  // the variables first, then by kind: private ones and functions last, longer names first; not by height (A is tallest)
  EXPECT_EQ(kids, (std::vector<std::string>{"p@m#variables", "p@m::Cccc", "p@m::A", "p@m::run", "p@m::Bbbbbb"}));
  std::map<std::string, std::size_t> at;
  for (std::size_t i = 0; i < doc.nodes.size(); ++i) at[doc.nodes[i].id] = i;
  for (const auto& n : doc.nodes)
    if (!n.parent.empty()) EXPECT_LT(at.at(n.parent), at.at(n.id)) << n.id;  // each node after its parent
}

TEST_F(TestSceneMeasures, TheDocumentCarriesDsPlacementProfile) {
  const drift::core::scene::SceneDocument doc = sceneOf(
                                                    "package p {\n"
                                                    "  interface I {\n"
                                                    "    operation o() -> int\n"
                                                    "  }\n"
                                                    "  module m {\n"
                                                    "    class A { + f(x) -> int }\n"
                                                    "  }\n"
                                                    "}\n")
                                                    .doc;
  const drift::core::scene::PlacementProfile& p = doc.placement;
  EXPECT_DOUBLE_EQ(p.unit.head, 22);
  EXPECT_DOUBLE_EQ(p.unit.step, 11);
  EXPECT_DOUBLE_EQ(p.unit.minW, 150);
  EXPECT_DOUBLE_EQ(p.unit.maxW, 430);
  EXPECT_DOUBLE_EQ(p.iface.fixedW, 360);
  EXPECT_DOUBLE_EQ(p.package.portLeft, 300);
  EXPECT_DOUBLE_EQ(p.module.atLeast, 260);
  EXPECT_EQ(p.inherits, (std::vector<std::string>{"inherits", "realises"}));
  EXPECT_TRUE(p.trees && p.treesFirst && p.ports && p.ifacesFirst && p.inheritOrder && p.sortByHeight);
  EXPECT_FALSE(p.roomForModules);
  const drift::core::scene::Node* row = node(doc, "p@m::A::f");
  ASSERT_NE(row, nullptr);
  EXPECT_GT(row->measures.text, row->measures.name);  // a row's name alone, + f, is narrower than + f(x) → int
  EXPECT_GT(row->measures.name, 0);
  EXPECT_GT(node(doc, "p@m")->measures.head, 0);
  EXPECT_GT(node(doc, "p")->measures.head, 0);
}

}  // namespace
