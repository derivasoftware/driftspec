// @verifies VER-00125-2
#include <gtest/gtest.h>

#include <map>
#include <nlohmann/json.hpp>

#include "IrJson.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/model/SequenceTree.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/IrExport.hpp"

namespace {

/// Block 3: behaviour bound to the static model, over tests/corpus/behaviour (its `!` lines are the oracle).
class TestBehaviour : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  std::map<std::string, int> byCode;

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/behaviour")) {
      ASSERT_FALSE(f.hasSyntaxErrors) << f.path;
      binder.bind(f);
    }
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    for (const auto& f : model.findings()) ++byCode[f.code];
  }

  const drift::ds::model::Relation* relation(const std::string& kind, const std::string& from, const std::string& to) const {
    for (const auto& r : model.index().all()) {
      if (r.kind == kind && r.from == from && r.to == to) return &r;
    }
    return nullptr;
  }

  nlohmann::json diagram(const std::string& name) {
    return nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:" + name));
  }
};

// @verifies VER-00048-1
// @verifies VER-00054-2
TEST_F(TestBehaviour, TheOracleFindings) {
  EXPECT_EQ(byCode["W-REF-UNDECLARED"], 0);     // Parser and binder nobody designs: text (DS-18)
  EXPECT_EQ(byCode["E-MSG-ARITY"], 1);          // Model::find(id, scope)
  EXPECT_EQ(byCode["W-ACTION-UNDECLARED"], 1);  // / report is Model's
  EXPECT_EQ(byCode["W-MSG-UNDECLARED"], 0);
  EXPECT_EQ(byCode["E-DUPLICATE-IDENTITY"], 1);  // the default scenario of checkMessage declared again from another module
}

// @verifies VER-00027-1
TEST_F(TestBehaviour, ABehaviourIsIdentifiedByItsSubject) {
  ASSERT_NE(model.find("ds@ds::Checker::run::sequence"), nullptr);
  ASSERT_NE(model.find("ds@ds::Checker::resolveReference::sequence/duplicate-identity"), nullptr);
  // written in module scenarios, identified by its subject: scenarios may live anywhere
  ASSERT_NE(model.find("ds@ds::Checker::resolveReference::sequence/timeout"), nullptr);
  EXPECT_EQ(model.find("ds@scenarios::ds::Checker::resolveReference::sequence/timeout"), nullptr);
  EXPECT_NE(relation("calls", "ds@ds::Checker::resolveReference::sequence/timeout::m0", "ds@ds::Checker::resolve"), nullptr);
  EXPECT_NE(relation("behaviour-of", "ds@ds::Checker::run::sequence", "ds@ds::Checker::run"), nullptr);
  EXPECT_NE(relation("behaviour-of", "ds@ds::Checker::state", "ds@ds::Checker"), nullptr);
}

// @verifies VER-00028-6
TEST_F(TestBehaviour, ParticipantsComeFromTheStaticContext) {
  // self, the attribute `model`, the parameter `binder`: resolved without a participant line
  const drift::ds::model::Entity* m0 = model.find("ds@ds::Checker::run::sequence::m0");
  ASSERT_NE(m0, nullptr);
  EXPECT_EQ(m0->fields.at("to"), "binder");
  EXPECT_EQ(m0->fields.at("type"), "ds@ds::Binder");
  EXPECT_NE(relation("calls", "ds@ds::Checker::run::sequence::m0", "ds@ds::Binder::references"), nullptr);
  const drift::ds::model::Entity* m1 = model.find("ds@ds::Checker::resolveReference::sequence::m1");
  ASSERT_NE(m1, nullptr);
  EXPECT_EQ(m1->fields.at("type"), "ds@ds::Model");  // the attribute, by name
  EXPECT_NE(relation("calls", m1->id, "ds@ds::Model::declare"), nullptr);
}

// @verifies VER-00030-2
TEST_F(TestBehaviour, AMessageToAnOperationWithABehaviourExpandsToIt) {
  EXPECT_NE(relation("expands-to", "ds@ds::Checker::run::sequence::m1", "ds@ds::Checker::resolveReference::sequence"), nullptr);
  EXPECT_EQ(model.find("ds@ds::Checker::run::sequence::m1")->fields.at("expands"), "ds@ds::Checker::resolveReference::sequence");
}

// @verifies VER-00029-2
TEST_F(TestBehaviour, AnAltHoldsItsSidesAsBranchesAndEachSideItsSteps) {
  const std::string seq = "ds@ds::Checker::resolveReference::sequence";
  const drift::ds::model::Entity* alt = model.find(seq + "::f0");
  ASSERT_NE(alt, nullptr);
  EXPECT_EQ(alt->fields.at("kind"), "alt");
  EXPECT_EQ(alt->fields.at("condition"), "target is empty");
  // the tree as written (DS-172): the sequence holds m0, the alt and m3; the alt its two sides; the first side its calls
  const std::vector<std::string> top = {seq + "::m0", seq + "::f0", seq + "::m3"};
  EXPECT_EQ(model.index().children(seq), top);
  const std::vector<std::string> sides = {seq + "::f0::b0", seq + "::f0::b1"};
  EXPECT_EQ(model.index().children(seq + "::f0"), sides);
  const std::vector<std::string> first = {seq + "::m1", seq + "::m2"};
  EXPECT_EQ(model.index().children(seq + "::f0::b0"), first);
  EXPECT_TRUE(model.index().children(seq + "::f0::b1").empty());  // an else with nothing in it
  const drift::ds::model::SequenceTree tree(model, seq);
  EXPECT_EQ(tree.first(seq + "::f0"), seq + "::m1");
  EXPECT_EQ(tree.firstOf(seq + "::f0", 1), "");
  EXPECT_FALSE(tree.twoSides(seq + "::f0"));
}

// @verifies VER-00122-1
TEST_F(TestBehaviour, EveryEntityKnowsWhereItEndsAsWellAsWhereItStarts) {
  // the place right after its last character, so a tool that edits the text needs no parser of its own (DS-172)
  const drift::ds::model::Entity* alt = model.find("ds@ds::Checker::resolveReference::sequence::f0");
  ASSERT_NE(alt, nullptr);
  EXPECT_GT(alt->location.endLine, alt->location.line);  // the alt spans its two sides
  const drift::ds::model::Entity* m = model.find("ds@ds::Checker::resolveReference::sequence::m0");
  ASSERT_NE(m, nullptr);
  EXPECT_EQ(m->location.endLine, m->location.line);  // a message is one line
  EXPECT_GT(m->location.endColumn, m->location.column);
}

// @verifies VER-00030-2
TEST_F(TestBehaviour, CouplingIsDerivedFromWhatABehaviourTouchesOutsideItsModule) {
  EXPECT_NE(relation("couples-structural", "ds@lsp::Publisher::publish::sequence", "ds@ds::Model"), nullptr);
  EXPECT_NE(relation("couples-transient", "ds@lsp::Publisher::publish::sequence", "ds@ds::Checker"), nullptr);
  // inside ds nothing couples: cohesion
  for (const auto& r : model.index().all()) EXPECT_FALSE(r.kind.rfind("couples", 0) == 0 && r.from.rfind("ds@ds::", 0) == 0) << r.from;
}

// @verifies VER-00031-1
// @verifies VER-00055-1
TEST_F(TestBehaviour, StateEventsAndActionsAreOperations) {
  EXPECT_NE(relation("on", "ds@ds::Checker::state", "ds@ds::Checker::run"), nullptr);
  EXPECT_NE(relation("on", "ds@ds::Checker::state", "ds@ds::Checker::resolveReference"), nullptr);
}

// @verifies VER-00037-9
TEST_F(TestBehaviour, ASequenceDiagramExpandsByDepthAndLinksAtDepthZero) {
  const nlohmann::json deep = diagram("SEQ_Run");
  int lifelines = 0, frames = 0;
  for (const auto& n : deep["nodes"]) {
    lifelines += n["kind"] == "lifeline";
    frames += n["kind"] == "frame" && n["classifier"] != "call";  // an expanded call's frame is the depth's (DS-713)
  }
  EXPECT_EQ(lifelines, 6);  // caller, self, binder, model, and the unresolved binder/parser of checkMessage
  EXPECT_EQ(frames, 3);     // loop, alt (inlined), loop
  bool altSpansExpansion = false;
  for (const auto& n : deep["nodes"])
    altSpansExpansion |= n["kind"] == "frame" && n["label"] == "loop each reference" && n["span"][1] > n["span"][0];
  EXPECT_TRUE(altSpansExpansion);
  const nlohmann::json shallow = diagram("SEQ_Run_Overview");
  int links = 0;
  for (const auto& e : shallow["edges"]) links += e.contains("href");
  EXPECT_EQ(links, 2);                     // resolveReference and checkMessage are reachable, not inlined
  EXPECT_EQ(shallow["edges"].size(), 8u);  // the caller's run(binder) first; run's return is drawn as written: void
  EXPECT_EQ(shallow["edges"][0]["from"], "caller");
  EXPECT_EQ(shallow["edges"][0]["label"], "run(binder: Binder)");
}

// @verifies VER-00145-1
TEST_F(TestBehaviour, ADiagramThatClosesTheModulesKeepsOnlyWhatCrossesThem) {
  const nlohmann::json lifted = diagram("SEQ_Modules");  // close: module, over every behaviour of ds and lsp
  bool ds = false, lsp = false, aClass = false, inside = false, crossing = false;
  for (const auto& n : lifted["nodes"]) {
    ds = ds || n["id"] == "ds@ds";
    lsp = lsp || n["id"] == "ds@lsp";
    aClass = aClass || n["id"] == "ds@ds::Checker" || n["id"] == "ds@lsp::Publisher";
  }
  for (const auto& e : lifted["edges"]) {
    inside = inside || (e["from"] == "ds@ds" && e["to"] == "ds@ds");
    crossing = crossing || (e["from"] == "ds@lsp" && e["to"] == "ds@ds" && e["label"] == "Model::find(id)");
  }
  EXPECT_TRUE(ds && lsp);  // one lifeline for each module
  EXPECT_FALSE(aClass);    // and none for a class inside one
  EXPECT_FALSE(inside);    // what a module does inside is not drawn
  EXPECT_TRUE(crossing);   // the publisher asks the model: it says which class takes it
}

}  // namespace

namespace {

std::vector<std::string> unreachable(const std::string& machine, const std::string& holds = "") {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(parser.parseText("door.ds",
                               "package app {\n"
                               "  module shop {\n"
                               "    class Door {\n" +
                                   holds +
                                   "      + open() -> none\n"
                                   "      + close() -> none\n"
                                   "    }\n"
                                   "    state Door {\n" +
                                   machine +
                                   "    }\n"
                                   "  }\n"
                                   "}\n"));
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  std::vector<std::string> out;
  for (const auto& f : model.findings())
    if (f.code == "W-STATE-UNREACHABLE") out.push_back(f.message);
  return out;
}

}  // namespace

TEST(TestStateReach, AStateNothingLeadsToFromTheInitialOneIsAFinding) {
  // DS-53: Lost leaves for Shut, but no transition enters it
  const auto found = unreachable(
      "      initial Shut\n"
      "      Shut -> Open on open\n"
      "      Open -> Shut on close\n"
      "      Lost -> Shut on close\n");
  ASSERT_EQ(found.size(), 1U);
  EXPECT_NE(found[0].find("the state Lost of Door"), std::string::npos) << found[0];
}

TEST(TestStateReach, AMachineEveryStateOfWhichIsReachedOrWithNoInitialStateSaysNothing) {
  EXPECT_TRUE(unreachable("      initial Shut\n"
                          "      Shut -> Open on open\n"
                          "      Open -> Shut on close\n")
                  .empty());
  EXPECT_TRUE(unreachable("      Shut -> Open on open\n"
                          "      Lost -> Shut on close\n")
                  .empty());  // where it starts cannot be told
}

TEST(TestStateReach, TheWalkStartsWhereTheMachineStartsWhenItsStartIsNotWritten) {
  // DS-253: no `initial`, and the states have rules: a door starts not ajar, so in Shut, and Lost is still found
  const std::string rules =
      "      Shut if not ajar\n"
      "      Open if ajar\n"
      "      Shut -> Open on open\n"
      "      Open -> Shut on close\n"
      "      Lost -> Shut on close\n";
  const auto found = unreachable(rules, "      - ajar: bool = false\n");
  ASSERT_EQ(found.size(), 1U);
  EXPECT_NE(found[0].find("the state Lost of Door from its initial state Shut"), std::string::npos) << found[0];
  // a door that starts ajar starts in Open, and from there too nothing leads to Lost
  EXPECT_EQ(unreachable(rules, "      - ajar: bool = true\n").size(), 1U);
  // defaults that tell no state give no start: nothing is said
  EXPECT_TRUE(unreachable(rules, "      - ajar: bool\n").empty());
}
