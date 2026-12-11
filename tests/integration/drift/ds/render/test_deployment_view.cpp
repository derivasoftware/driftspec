#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "IrJson.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/IrExport.hpp"

namespace {

/// A class diagram that includes deployments draws them (DS-894 slice 4, DS-950): a box held by several deployments
/// drawn in each, and the modules' relations lifted onto the modules, their kinds kept, by §2.1 of the plan.
class TestDeploymentView : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void load(const std::string& text) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    binder.bind(parser.parseText("a.ds", text));
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  nlohmann::json diagram(const std::string& name) {
    return nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:" + name));
  }

  static const nlohmann::json* node(const nlohmann::json& ir, const std::string& id) {
    for (const auto& n : ir["nodes"])
      if (n["id"] == id) return &n;
    return nullptr;
  }

  static std::vector<std::string> edges(const nlohmann::json& ir) {
    std::vector<std::string> out;
    for (const auto& e : ir["edges"])
      out.push_back(e["from"].get<std::string>() + " -> " + e["to"].get<std::string>() + " " + e["kind"].get<std::string>());
    return out;
  }

  static constexpr const char* kCore =
      "package core {\n"
      "  module memory {\n"
      "    class Region { }\n"
      "  }\n"
      "  module parse {\n"
      "    class Parser {\n"
      "      - refs region_: core@memory::Region\n"
      "    }\n"
      "  }\n"
      "  deployment libcore {\n"
      "    kind: library\n"
      "    @contains core@memory\n"
      "    @contains core@parse\n"
      "  }\n"
      "}\n"
      "package app {\n"
      "  module main {\n"
      "    class Cli {\n"
      "      - owns parser_: core@parse::Parser\n"
      "    }\n"
      "  }\n"
      "  deployment tool {\n"
      "    kind: executable\n"
      "    @contains app@main\n"
      "    @contains core@libcore\n"
      "  }\n"
      "  deployment browser {\n"
      "    kind: library\n"
      "    @contains core@memory\n"
      "  }\n"
      "}\n";
};

TEST_F(TestDeploymentView, ADeploymentIsDrawnAsAContainerWithItsKind) {
  load(std::string(kCore) + "diagram shipped {\n  kind: class\n  include: core@libcore\n}\n");
  const auto ir = diagram("shipped");
  const auto* lib = node(ir, "core@libcore");
  ASSERT_NE(lib, nullptr);
  EXPECT_EQ((*lib)["kind"], "container");
  EXPECT_EQ((*lib)["label"],
            "libcore \xC2\xAB"
            "library\xC2\xBB");
  // what it captures is drawn in it, under the path of the capture, and knows its home
  const auto* memory = node(ir, "core@libcore::memory");
  ASSERT_NE(memory, nullptr);
  EXPECT_EQ((*memory)["parent"], "core@libcore");
  EXPECT_EQ((*memory)["refs"]["home"], "core@memory");
}

TEST_F(TestDeploymentView, TheSameModuleIsDrawnInEveryDeploymentThatHoldsIt) {
  load(std::string(kCore) + "diagram shipped {\n  kind: class\n  include: app@tool, app@browser\n}\n");
  const auto ir = diagram("shipped");
  EXPECT_NE(node(ir, "app@tool::libcore::memory"), nullptr);  // in libcore, inside tool
  EXPECT_NE(node(ir, "app@browser::memory"), nullptr);
  ASSERT_NE(node(ir, "app@tool::libcore"), nullptr);
  EXPECT_EQ((*node(ir, "app@tool::libcore"))["parent"], "app@tool");
}

TEST_F(TestDeploymentView, ARelationIsDrawnOnceBetweenTheCopiesOneDeploymentHoldsWithItsKindKept) {
  load(std::string(kCore) + "diagram shipped {\n  kind: class\n  include: app@tool, app@browser\n}\n");
  const auto list = edges(diagram("shipped"));
  const std::set<std::string> drawn(list.begin(), list.end());
  EXPECT_EQ(list.size(), drawn.size());
  // the class relations, lifted onto their modules: owns stays composition, refs stays aggregation (§2.1)
  EXPECT_EQ(drawn, (std::set<std::string>{"app@tool::main -> app@tool::libcore::parse composition",
                                          "app@tool::libcore::parse -> app@tool::libcore::memory aggregation"}));
}

TEST_F(TestDeploymentView, ADiagramThatIncludesAnythingElseIsAClassDiagramAsBefore) {
  load(std::string(kCore) + "diagram mixed {\n  kind: class\n  include: core@libcore, app@main::*\n}\n");
  const auto ir = diagram("mixed");
  EXPECT_NE(node(ir, "app@main::Cli"), nullptr);
  EXPECT_EQ(node(ir, "core@libcore::memory"), nullptr);
}

TEST_F(TestDeploymentView, TodoQ7_ARelationBetweenCopiesNoRuleChoosesIsDrawn) {
  GTEST_SKIP() << "DS-950 Q7: two deployments that each hold both ends, neither of them the home: §2.1 does not say "
                  "which copy the relation leaves; not drawn until the Owner says";
}

TEST_F(TestDeploymentView, TodoQ7_ACaptureOutsideItsHomeIsMarked) {
  GTEST_SKIP() << "DS-950 Q7: how a capture outside its home is marked (dashed outline proposed) is the Owner's";
}

}  // namespace
