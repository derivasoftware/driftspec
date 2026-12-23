// @verifies VER-00970-1
#include <gtest/gtest.h>

#include <map>
#include <nlohmann/json.hpp>
#include <string>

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

/// The rules on a drawn class diagram (REQ-00970-1): with show: rules, each class a rule speaks of carries one note,
/// by name the rules it breaks, then one line counting the others, as the map's logic perspective says it.
class TestRulesDrawn : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    binder.bind(parser.parseText("a.ds",
                                 "package p {\n"
                                 "  requirement REQ-00001-1: The core shall not own anything of render\n"
                                 "  module render {\n"
                                 "    class Canvas { }\n"
                                 "  }\n"
                                 "  module core {\n"
                                 "    class Model {\n"
                                 "      + canvas: p@render::Canvas\n"
                                 "    }\n"
                                 "    class Link {\n"
                                 "      + send(msg: int) -> bool\n"
                                 "    }\n"
                                 "    class Client {\n"
                                 "      - refs link: Link\n"
                                 "    }\n"
                                 "    definition owns-in(a, b) {\n"
                                 "      if m in a, m owns b\n"
                                 "    }\n"
                                 "    rule blind {\n"
                                 "      @requirement REQ-00001-1\n"
                                 "      for class c in p@core\n"
                                 "      never owns-in(c, x), x in p@render\n"
                                 "    }\n"
                                 "    rule concrete {\n"
                                 "      @requirement REQ-00001-1\n"
                                 "      for method m in p@core\n"
                                 "      never m is abstract\n"
                                 "    }\n"
                                 "  }\n"
                                 "}\n"
                                 "diagram withRules {\n"
                                 "  kind: class\n"
                                 "  include: p@core, p@render\n"
                                 "  show: rules\n"
                                 "}\n"
                                 "diagram without {\n"
                                 "  kind: class\n"
                                 "  include: p@core, p@render\n"
                                 "}\n"));
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  /// each note of a diagram, by the box it hangs on: its label and its classifier
  std::map<std::string, std::pair<std::string, std::string>> notes(const std::string& name) {
    const auto doc = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:" + name));
    std::map<std::string, std::pair<std::string, std::string>> out;
    for (const auto& e : doc["edges"])
      if (e.value("kind", "") == "attachment")
        for (const auto& n : doc["nodes"])
          if (n["id"] == e["from"]) out[e["to"].get<std::string>()] = {n.value("label", ""), n.value("classifier", "")};
    return out;
  }
};

TEST_F(TestRulesDrawn, AClassDiagramThatShowsRulesHangsOnEachClassTheRulesThatSpeakOfItTheBrokenOneByName) {
  const auto drawn = notes("withRules");
  EXPECT_EQ(drawn.at("p@core::Client"), (std::pair<std::string, std::string>{"· 1 rule", "rule"}));
  EXPECT_EQ(drawn.at("p@core::Model"), (std::pair<std::string, std::string>{"✗ blind", "breach"}));
  EXPECT_EQ(drawn.count("p@render::Canvas"), 0u);  // no rule ranges over render
}

TEST_F(TestRulesDrawn, ARuleThatSpeaksOfAMemberCountsForItsClass) {
  // concrete ranges over methods: Link's send lands on Link, beside blind, which ranges over the classes
  EXPECT_EQ(notes("withRules").at("p@core::Link").first, "· 2 rules");
}

TEST_F(TestRulesDrawn, AClassDiagramThatDoesNotShowRulesDrawsNoNoteOfThem) { EXPECT_TRUE(notes("without").empty()); }

}  // namespace
