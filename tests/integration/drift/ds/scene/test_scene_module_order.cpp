// @verifies VER-00085-1
#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/core/scene/Placer.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/scene/Scene.hpp"

namespace {

/// In a package, a module whose classes are inherited from comes before the modules that inherit from them
/// (REQ-00076-1), however long the chain and whatever the order the modules come in; modules that inherit nothing
/// of each other keep that order, and so do modules that inherit from each other.
class TestSceneOrderOfModules : public ::testing::Test {
 protected:
  /// The modules of package p in the order the scene places them, for a design written as text.
  static std::vector<std::string> modules(const std::string& text) {
    const drift::ds::model::Metamodel metamodel;
    drift::ds::model::Model model{metamodel};
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    binder.bind(parser.parseText("order.ds", text));
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    const drift::core::scene::SceneDocument doc = drift::ds::scene::Scene(model, metamodel).build();
    // where driftcore places them from ds's measures and profile, as the scene is written (REQ-01730-2): shelf by
    // shelf, left to right; the document gives them in the order they are read
    const drift::core::scene::PlacedScene placed = drift::core::scene::Placer(doc, doc.placement).place({});
    std::vector<std::pair<std::pair<double, double>, std::string>> at;
    for (std::size_t i = 0; i < doc.nodes.size(); ++i)
      if (doc.nodes[i].parent == "p" && doc.nodes[i].kind == "module")
        at.push_back({{placed.boxes[i].y, placed.boxes[i].x}, doc.nodes[i].id});
    std::sort(at.begin(), at.end());
    std::vector<std::string> out;
    for (const auto& a : at) out.push_back(a.second);
    return out;
  }
};

TEST_F(TestSceneOrderOfModules, AChainOfBasesIsPlacedBaseFirstThoughItsHeirsComeFirst) {
  const std::vector<std::string> placed = modules(
      "package p {\n"
      "  module a {\n"
      "    class A : b::B { + f() -> void }\n"
      "  }\n"
      "  module b {\n"
      "    class B : c::C { + g() -> void }\n"
      "  }\n"
      "  module c {\n"
      "    class C { + h() -> void }\n"
      "  }\n"
      "}\n");
  EXPECT_EQ(placed, (std::vector<std::string>{"p@c", "p@b", "p@a"}));
}

TEST_F(TestSceneOrderOfModules, OnlyABaseMovesAModuleThatInheritsNothingKeepsItsPlace) {
  const std::vector<std::string> placed = modules(
      "package p {\n"
      "  module m {\n"
      "    class M { + f() -> void }\n"
      "  }\n"
      "  module n {\n"
      "    class N : o::O { + g() -> void }\n"
      "  }\n"
      "  module o {\n"
      "    class O { + h() -> void }\n"
      "  }\n"
      "}\n");
  EXPECT_EQ(placed, (std::vector<std::string>{"p@m", "p@o", "p@n"}));
}

TEST_F(TestSceneOrderOfModules, ModulesThatInheritFromEachOtherKeepTheirOrderAfterTheirBase) {
  const std::vector<std::string> placed = modules(
      "package p {\n"
      "  module a {\n"
      "    class A : b::B { + f() -> void }\n"
      "    class D : c::C { + g() -> void }\n"
      "  }\n"
      "  module b {\n"
      "    class B : c::C { + h() -> void }\n"
      "    class E : a::D { + i() -> void }\n"
      "  }\n"
      "  module c {\n"
      "    class C { + j() -> void }\n"
      "  }\n"
      "}\n");
  EXPECT_EQ(placed, (std::vector<std::string>{"p@c", "p@a", "p@b"}));
}

}  // namespace
