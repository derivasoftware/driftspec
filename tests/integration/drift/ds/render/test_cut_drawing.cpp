// @verifies VER-00142-1
#include <gtest/gtest.h>

#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <utility>

#include "IrJson.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/query/Filter.hpp"
#include "drift/ds/render/IrExport.hpp"

namespace {

/// The cut of a diagram as it is drawn and as it is asked (DS-229), over tests/corpus/cut: one shop
/// through several cuts.
class TestCutDrawing : public ::testing::Test {
 protected:
  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/cut")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  nlohmann::json diagram(const std::string& name) {
    return nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:" + name));
  }

  static std::string kindOf(const nlohmann::json& ir, const std::string& id) {
    for (const auto& n : ir["nodes"]) {
      if (n["id"] == id) return n["kind"];
    }
    return "";
  }

  static bool edge(const nlohmann::json& ir, const std::string& from, const std::string& to) {
    for (const auto& e : ir["edges"]) {
      if (e["from"] == from && e["to"] == to) return true;
    }
    return false;
  }

  static std::set<std::string> ids(const nlohmann::json& ir) {
    std::set<std::string> out;
    for (const auto& n : ir["nodes"]) out.insert(n["id"].get<std::string>());
    return out;
  }

  int findings(const std::string& code, const std::string& about) const {
    int found = 0;
    for (const auto& f : model.findings()) found += f.code == code && f.message.find(about) != std::string::npos;
    return found;
  }

  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
};

TEST_F(TestCutDrawing, CloseClosesTheBoxItNamesAndTheRestStaysOpen) {
  const auto ir = diagram("HLD_Close");
  EXPECT_EQ(kindOf(ir, "shop@warehouse"), "box");
  EXPECT_EQ(kindOf(ir, "shop@warehouse@stock"), "");  // what a closed box holds is not drawn
  EXPECT_EQ(kindOf(ir, "shop@sales"), "container");
  EXPECT_EQ(kindOf(ir, "shop@sales@desk"), "container");
  EXPECT_EQ(kindOf(ir, "shop@sales@desk::Desk"), "box");
}

TEST_F(TestCutDrawing, AnEdgeThatLosesAnEndToAClosedBoxIsLiftedToIt) {
  const auto ir = diagram("HLD_Close");
  EXPECT_TRUE(edge(ir, "shop@sales@desk::Desk", "shop@warehouse"));  // the desk refers to the counter, inside the warehouse
}

TEST_F(TestCutDrawing, AKindClosesTheBoxesOfThatKindWhereverTheyAre) {
  const auto ir = diagram("HLD_Modules");
  for (const char* module : {"shop@sales@desk", "shop@sales@till", "shop@warehouse@stock", "shop@warehouse@supply"})
    EXPECT_EQ(kindOf(ir, module), "box") << module;
  for (const char* package : {"shop@sales", "shop@warehouse", "shop@bank"}) EXPECT_EQ(kindOf(ir, package), "container") << package;
  EXPECT_EQ(kindOf(ir, "shop@warehouse@counter"), "box");  // an interface is no module: drawn as it is
  const auto packages = diagram("HLD_Packages");
  EXPECT_EQ(ids(packages), (std::set<std::string>{"shop@bank", "shop@sales", "shop@shell", "shop@warehouse"}));
}

// @verifies VER-00143-1
TEST_F(TestCutDrawing, OpenGoesThroughWhatCloseCloses) {
  const auto ir = diagram("HLD_Till");
  EXPECT_EQ(kindOf(ir, "shop@sales@till"), "container");
  EXPECT_EQ(kindOf(ir, "shop@sales@till::Till"), "box");
  EXPECT_EQ(kindOf(ir, "shop@sales@desk"), "box");  // the other modules stay closed
  EXPECT_EQ(kindOf(ir, "shop@warehouse@stock"), "box");
}

// @verifies VER-00143-1
TEST_F(TestCutDrawing, OpenAloneStillClosesEveryOtherBox) {
  const auto ir = diagram("HLD_Open");
  EXPECT_EQ(ids(ir),
            (std::set<std::string>{"shop@bank", "shop@sales", "shop@sales@desk", "shop@sales@till", "shop@shell", "shop@warehouse"}));
  EXPECT_EQ(kindOf(ir, "shop@sales"), "container");
  EXPECT_EQ(kindOf(ir, "shop@sales@desk"), "box");
}

// @verifies VER-00144-1
TEST_F(TestCutDrawing, ADiagramDrawsTheCutItTakesFromAnotherAndAddsItsOwn) {
  EXPECT_EQ(ids(diagram("HLD_Borrowed")), ids(diagram("HLD_Till")));
  const auto more = diagram("HLD_BorrowedAndMore");
  EXPECT_EQ(kindOf(more, "shop@sales@desk"), "box");  // the modules close, as in the diagram it takes
  EXPECT_EQ(kindOf(more, "shop@warehouse@stock"), "container");
  EXPECT_EQ(kindOf(more, "shop@warehouse@stock::Shelf"), "box");
}

TEST_F(TestCutDrawing, ACloseThatNamesNoBoxIsAFindingAndAKindIsNone) {
  EXPECT_EQ(findings("W-DIAGRAM-UNDECLARED", "HLD_Cellar closes shop@cellar"), 1);
  EXPECT_EQ(findings("W-DIAGRAM-UNDECLARED", "module"), 0);  // a kind of box names no box, and is no broken reference
  EXPECT_EQ(findings("W-DIAGRAM-UNDECLARED", "package"), 0);
}

// @verifies VER-00144-1
TEST_F(TestCutDrawing, ACutTakenFromADiagramNobodyDeclaresIsAFindingAndStillDraws) {
  EXPECT_EQ(findings("W-DIAGRAM-UNDECLARED", "HLD_Lost takes the cut of HLD_Nowhere"), 1);
  EXPECT_EQ(ids(diagram("HLD_Lost")), ids(diagram("CL_Everything")));
}

TEST_F(TestCutDrawing, TheQueryShowsWhatTheDrawingDrawsUnderEveryCut) {
  for (const char* name :
       {"CL_Everything", "HLD_Open", "HLD_Close", "HLD_Modules", "HLD_Till", "HLD_Packages", "HLD_Borrowed", "HLD_BorrowedAndMore"}) {
    const auto filter = drift::ds::query::FilterFactory::of(metamodel, *model.find(std::string("diagram:") + name));
    EXPECT_EQ(filter->select(model), ids(diagram(name))) << name;
  }
}

// @verifies VER-00153-2
TEST_F(TestCutDrawing, ARelationLiftedOntoClosedBoxesIsOneOfTwoBondsAndOneArrowOfEachAtMost) {
  const auto ir = diagram("HLD_Packages");  // close: package
  std::multiset<std::string> salesToWarehouse, shellToSales;
  for (const auto& e : ir["edges"]) {
    if (e["from"] == "shop@sales" && e["to"] == "shop@warehouse") salesToWarehouse.insert(e["kind"].get<std::string>());
    if (e["from"] == "shop@shell" && e["to"] == "shop@sales") shellToSales.insert(e["kind"].get<std::string>());
  }
  // the desk keeps a reference to the counter, and calls it: a structural bond and a use, once each
  EXPECT_EQ(salesToWarehouse, (std::multiset<std::string>{"association", "dependency"}));
  EXPECT_EQ(shellToSales, (std::multiset<std::string>{"dependency"}));  // the shell only calls the desk
  for (const auto& e : ir["edges"]) EXPECT_TRUE(e["refs"]["bond"] == "structural" || e["refs"]["bond"] == "uses");
}

// @verifies VER-00171-1
TEST_F(TestCutDrawing, AUseBetweenTwoBoxesSaysTheInterfacesItGoesThrough) {
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::model::Model other{metamodel};
  drift::ds::bind::Binder binder(other, metamodel);
  binder.bind(parser.parseText("a.ds",
                               "package p {\n"
                               "  package tool {\n"
                               "    interface door {\n      kind: library\n      operation ask(question: string) -> string\n    }\n"
                               "    sequence door::ask {\n      return answer\n    }\n"
                               "    module core {\n      class Core {\n        + run() -> none\n      }\n    }\n"
                               "  }\n"
                               "  package app {\n"
                               "    module ui {\n"
                               "      class Screen {\n        @consumes p@tool@door\n        + show(question: string) -> string\n      }\n"
                               "      sequence Screen::show {\n        local door: p@tool@door\n        -> door.ask(question) -> answer\n  "
                               "      return answer\n      }\n"
                               "      class Plain {\n        + refs core: p@tool@core::Core\n      }\n"
                               "    }\n"
                               "  }\n"
                               "}\n"
                               "diagram HLD {\n  kind: class\n  include: p@*\n  close: package\n}\n"));
  drift::ds::check::CheckerFactory::make(other, metamodel)->run(binder.notes());
  const auto ir = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(other, metamodel), "diagram:HLD"));
  std::string use, structural = "none";
  for (const auto& e : ir["edges"]) {
    if (e["from"] != "p@app" || e["to"] != "p@tool") continue;
    if (e["refs"]["bond"] == "uses") use = e.value("title", "");
    if (e["refs"]["bond"] == "structural") structural = e.value("title", "");
  }
  EXPECT_EQ(use, "door: ask");  // the use goes through the door, and asks
  EXPECT_EQ(structural, "");    // the reference to the core is a bond: it says nothing
}

// @verifies VER-00153-2
TEST_F(TestCutDrawing, WithTheBoxesOpenEveryRelationKeepsItsOwnKind) {
  const auto ir = diagram("CL_Everything");
  std::set<std::string> kinds;
  for (const auto& e : ir["edges"]) kinds.insert(e["kind"].get<std::string>());
  EXPECT_EQ(kinds.count("composition"), 1U);  // the desk owns its price list
  EXPECT_EQ(kinds.count("aggregation"), 1U);  // and refers to the counter
  EXPECT_EQ(kinds.count("association"), 0U);  // nothing is lifted
}

// @verifies VER-00069-4
TEST_F(TestCutDrawing, AClosedBoxListsWhatItOffersByKindEachMarkedWithWhatItIs) {
  const auto modules = diagram("HLD_Modules");    // close: module
  const auto packages = diagram("HLD_Packages");  // close: package
  const auto listed = [](const nlohmann::json& ir, const std::string& id) {
    for (const auto& n : ir["nodes"])
      if (n["id"] == id) return std::make_pair(n["sections"].dump(), n["sectionKinds"].dump());
    return std::make_pair(std::string(), std::string());
  };
  // a module: its classes, then its dataclasses, a compartment each
  EXPECT_EQ(listed(modules, "shop@warehouse@stock"),
            (std::make_pair(std::string(R"([["Shelf"],["Box"]])"), std::string(R"(["class","dataclass"])"))));
  // each compartment by name
  EXPECT_EQ(listed(modules, "shop@sales@till"), (std::make_pair(std::string(R"([["Ledger","Till"]])"), std::string(R"(["class"])"))));
  // a package: its modules, then its interfaces
  EXPECT_EQ(listed(packages, "shop@warehouse"),
            (std::make_pair(std::string(R"([["stock","supply"],["counter"]])"), std::string(R"(["namespace","interface"])"))));
}

/// A design with only its high level: three boxes and one scenario between them (DS-230).
// @verifies VER-00154-1
TEST(TestWrittenLevel, AMessageWrittenBetweenTwoBoxesConnectsThemInTheDrawingOfTheBoxes) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(parser.parseText("shop.ds",
                               "package shop {\n"
                               "  usecase UC-00001-1 buy(item: string) -> int {\n"
                               "    title: Buy an item\n"
                               "    outcome default: bought\n"
                               "  }\n"
                               "  package sales { }\n"
                               "  package warehouse { }\n"
                               "  package bank { }\n"
                               "  sequence UC-00001-1 {\n"
                               "    -> sales.sell(item)\n"
                               "    sales -> warehouse.take(item)\n"
                               "    sales -> bank.pay(price)\n"
                               "  }\n"
                               "}\n"
                               "diagram HLD {\n  kind: class\n  include: shop@*\n}\n"));
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  const auto ir = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:HLD"));
  std::set<std::pair<std::string, std::string>> arrows;
  for (const auto& e : ir["edges"]) {
    EXPECT_EQ(e["kind"], "dependency");  // a message is a use
    arrows.insert({e["from"].get<std::string>(), e["to"].get<std::string>()});
  }
  // whoever asks for the use case is outside the design: no arrow into the sales from nowhere
  EXPECT_EQ(arrows, (std::set<std::pair<std::string, std::string>>{{"shop@sales", "shop@warehouse"}, {"shop@sales", "shop@bank"}}));
}

// DS-676: the module map of a procedural design, a class diagram that closes every module (examples/inih). Each module
// is one box marked as a module, its public functions its boundary and its static ones inside, and an arrow between two
// says, one a line, the public functions the one calls of the other.
// @verifies VER-00069-4
TEST(TestModuleMap, ModulesAreTheirPublicFunctionsAndAnArrowSaysWhichItCalls) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_EXAMPLES_DIR) + "/inih")) binder.bind(f);
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  ASSERT_TRUE(model.findings().empty()) << model.findings().front().message;
  const auto ir = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:MAP_inih"));
  bool ini = false;
  for (const auto& n : ir["nodes"]) {
    if (n["id"] != "inih@ini") continue;
    ini = true;
    EXPECT_EQ(n["classifier"], "namespace");
    EXPECT_EQ(n["sections"], nlohmann::json::parse(R"([["ini_parse", "ini_parse_file", "ini_parse_string"]])"));  // its static ones stay in
  }
  EXPECT_TRUE(ini);
  std::map<std::string, std::string> said;
  for (const auto& e : ir["edges"]) said[e["from"].get<std::string>() + " -> " + e["to"].get<std::string>()] = e.value("label", "");
  EXPECT_EQ(said["inih@config -> inih@ini"], "ini_parse\nini_parse_string");
  EXPECT_EQ(said["inih@main -> inih@config"], "config_defaults\nconfig_load");
}

}  // namespace
