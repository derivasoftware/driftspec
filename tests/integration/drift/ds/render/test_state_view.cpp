// @verifies VER-00067-1
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "IrJson.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/core/render/Ir.hpp"
#include "drift/core/render/Layout.hpp"
#include "drift/core/render/Svg.hpp"
#include "drift/core/theme/Theme.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/IrExport.hpp"
#include "drift/ds/render/Look.hpp"

namespace {

/// The style the drawings are written in, made once for the file (DS-393).
// built on first use, not when the executable starts: a test reaches the theme only if it uses it (DS-473)
const drift::ds::render::Look& look() {
  static const drift::ds::render::Look built;
  return built;
}
const drift::core::theme::Theme& theme() { return look().theme(); }

/// A state machine drawn, of an interface (its navigation) and of a class.
class TestStateView : public ::testing::Test {
 protected:
  nlohmann::json draw(const std::string& corpus, const std::string& diagram) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/" + corpus)) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    return nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:" + diagram));
  }

  static const nlohmann::json* edge(const nlohmann::json& ir, const std::string& from, const std::string& to) {
    for (const auto& e : ir["edges"]) {
      if (e["from"] == from && e["to"] == to) return &e;
    }
    return nullptr;
  }

  static const nlohmann::json* node(const nlohmann::json& ir, const std::string& id) {
    for (const auto& n : ir["nodes"]) {
      if (n["id"] == id) return &n;
    }
    return nullptr;
  }

  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
};

TEST_F(TestStateView, TheViewsAreBoxesWithWhatTheyShowAndWhatBindsThem) {
  const auto ir = draw("interfaces", "ST_Web");
  const auto* home = node(ir, "shop@web::state::Home");
  ASSERT_NE(home, nullptr);
  EXPECT_EQ((*home)["classifier"], "state");
  const std::string text = (*home)["sections"].dump();
  EXPECT_NE(text.find("A field for the code"), std::string::npos);
  EXPECT_NE(text.find("SREQ-00001-1"), std::string::npos);
  EXPECT_NE(text.find("CST-00001-1"), std::string::npos);
}

TEST_F(TestStateView, TheJumpsAreEdgesWithTheirEventAndGuard) {
  const auto ir = draw("interfaces", "ST_Web");
  const auto* buy = edge(ir, "shop@web::state::Home", "shop@web::state::Done");
  ASSERT_NE(buy, nullptr);
  EXPECT_EQ((*buy)["label"], "buy");
  const auto* stay = edge(ir, "shop@web::state::Home", "shop@web::state::Home");
  ASSERT_NE(stay, nullptr);
  EXPECT_EQ((*stay)["label"], "buy [refused]");
}

TEST_F(TestStateView, TheMachineStartsFromItsInitialState) {
  const auto ir = draw("interfaces", "ST_Web");
  EXPECT_NE(edge(ir, "shop@web::state::initial", "shop@web::state::Home"), nullptr);
  EXPECT_EQ(ir["nodes"][0]["id"], "shop@web::state::initial");
  EXPECT_EQ(ir["nodes"][1]["id"], "shop@web::state::Home");
}

TEST_F(TestStateView, AViewNoJumpNamesIsStillDrawn) {
  const auto ir = draw("interfaces", "ST_Web");
  EXPECT_NE(node(ir, "shop@web::state::Lost"), nullptr);
  EXPECT_NE(node(ir, "shop@web::state::Ghost"), nullptr);  // and what a jump names without a view
}

TEST_F(TestStateView, TheMachineOfAClassIsDrawnFromItsTransitionsAlone) {
  const auto ir = draw("behaviour", "STM_Checker");
  EXPECT_GE(ir["nodes"].size(), 2U);
  EXPECT_FALSE(ir["edges"].empty());
  EXPECT_EQ(ir.count("notice"), 0U);
}

TEST(TestSelfLoop, ARelationOfABoxWithItselfIsRoutedOutOfItsSideAndBack) {
  drift::core::render::IrDocument doc;
  doc.nodes.push_back({});
  doc.nodes[0].id = "a";
  doc.nodes[0].kind = "box";
  doc.nodes[0].label = "a";
  drift::core::render::IrEdge loop;
  loop.from = "a";
  loop.to = "a";
  loop.kind = "association";
  doc.edges.push_back(loop);
  const drift::core::render::LayoutResult out =
      drift::core::render::Layout(drift::core::render::Metrics::svg(theme().measures(drift::core::theme::Sink::svg)), look().notation())
          .place(doc);
  ASSERT_EQ(out.routes.count(0), 1U);
  ASSERT_EQ(out.routes.at(0).points.size(), 4U);
  EXPECT_EQ(out.routes.at(0).points.front().x, out.routes.at(0).points.back().x);
  EXPECT_GT(out.routes.at(0).points[1].x, out.routes.at(0).points.front().x);
}

/// A state diagram says its kind in the render-IR and is drawn by it (DS-443): its transitions are smooth curves, a
/// transition back to the same state a loop beside it with its label; a box diagram keeps its orthogonal routes, and a
/// layout not asked to route by the kind, as the terminal's, keeps them too.
// @verifies VER-00271-1
TEST_F(TestStateView, TheTransitionsAreCurvesAndALoopSitsBesideItsStateWhileOtherDiagramsStayOrthogonal) {
  const auto ir = draw("states", "STM_Ticket");
  EXPECT_EQ(ir["kind"], "state");
  const auto doc = drift::core::render::IrDocument::parse(ir.dump());
  // how many edges the drawing draws as curves: paths whose course has a cubic stretch
  const auto curves = [](const std::string& svg) {
    int n = 0;
    for (size_t at = svg.find("class=\"pr-edge pr-edge-"); at != std::string::npos; at = svg.find("class=\"pr-edge pr-edge-", at + 1)) {
      const size_t d = svg.find(" d=\"", at);
      const size_t end = svg.find('"', d + 4);
      if (svg.substr(d, end - d).find(" C") != std::string::npos) ++n;
    }
    return n;
  };
  EXPECT_GT(curves(drift::core::render::Svg(theme(), look().notation()).render(doc)), 0);
  const auto metrics = drift::core::render::Metrics::svg(theme().measures(drift::core::theme::Sink::svg));
  const drift::core::render::LayoutResult curved = drift::core::render::Layout(metrics, look().notation()).place(doc.bundled(), 0, true);
  const drift::core::render::LayoutResult straight = drift::core::render::Layout(metrics, look().notation()).place(doc, 0);
  ASSERT_FALSE(curved.routes.empty());
  for (const auto& r : curved.routes) {
    EXPECT_TRUE(r.second.curve);
    EXPECT_TRUE(r.second.label.has_value());
  }
  for (const auto& r : straight.routes) EXPECT_FALSE(r.second.curve);
  drift::core::render::IrDocument boxes;
  boxes.kind = "class";
  boxes.nodes.push_back({});
  boxes.nodes.push_back({});
  boxes.nodes[0].id = "a", boxes.nodes[0].kind = "box", boxes.nodes[0].label = "a";
  boxes.nodes[1].id = "b", boxes.nodes[1].kind = "box", boxes.nodes[1].label = "b";
  drift::core::render::IrEdge e;
  e.from = "a", e.to = "b", e.kind = "association";
  boxes.edges.push_back(e);
  EXPECT_EQ(curves(drift::core::render::Svg(theme(), look().notation()).render(boxes)), 0);
}

// DS-249: a state a rule computes is drawn with its rule
// @verifies VER-00160-1
TEST_F(TestStateView, AStateIsDrawnWithTheRuleThatComputesIt) {
  const auto ir = draw("states", "STM_Order");
  const auto* open = node(ir, "shop@order::Order::state::Open");
  ASSERT_NE(open, nullptr);
  EXPECT_EQ((*open)["sections"][0][0], "if status = Open, not cancelled");
  const auto* cancelled = node(ir, "shop@order::Order::state::Cancelled");
  ASSERT_NE(cancelled, nullptr);
  EXPECT_EQ((*cancelled)["sections"][0][0], "if cancelled, status != Shipped");
  // the jumps are drawn as they always were
  const auto* pay = edge(ir, "shop@order::Order::state::Open", "shop@order::Order::state::Paid");
  ASSERT_NE(pay, nullptr);
  EXPECT_EQ((*pay)["label"], "pay");
}

// @verifies VER-00160-1
TEST_F(TestStateView, AStateWithNoJumpIsStillDrawnAndOneWithTwoRulesShowsBoth) {
  const auto ir = draw("states", "STM_Lamp");
  const auto* dark = node(ir, "shop@order::Lamp::state::Dark");
  ASSERT_NE(dark, nullptr);
  ASSERT_EQ((*dark)["sections"][0].size(), 2u);
  EXPECT_EQ((*dark)["sections"][0][0], "if not lit");
  EXPECT_EQ((*dark)["sections"][0][1], "if broken, lit");
  EXPECT_NE(node(ir, "shop@order::Lamp::state::On"), nullptr);
}

// DS-249: nobody wrote `initial`: the machine starts in the state its subject's defaults are in
// @verifies VER-00159-1
TEST_F(TestStateView, AMachineWithNoStartWrittenStartsWhereTheDefaultsOfItsSubjectAre) {
  const auto order = draw("states", "STM_Order");  // status = Open, cancelled = false: Open
  EXPECT_NE(edge(order, "shop@order::Order::state::initial", "shop@order::Order::state::Open"), nullptr);
  EXPECT_EQ(edge(order, "shop@order::Order::state::initial", "shop@order::Order::state::Paid"), nullptr);
  const auto lamp = draw("states", "STM_Lamp");  // lit = false: Dark
  EXPECT_NE(edge(lamp, "shop@order::Lamp::state::initial", "shop@order::Lamp::state::Dark"), nullptr);
}

// DS-250: a jump says the behaviours that call its event
// @verifies VER-00162-1
TEST_F(TestStateView, AJumpSaysTheBehavioursThatCallItsEventAndOneNobodyCallsSaysNothing) {
  const auto order = draw("states", "STM_Order");
  const auto* pay = edge(order, "shop@order::Order::state::Open", "shop@order::Order::state::Paid");
  ASSERT_NE(pay, nullptr);
  EXPECT_EQ((*pay)["label"], "pay");  // the label stays as it is written
  EXPECT_EQ((*pay)["title"], "pay is called in Desk::rush, Desk::sell");
  const auto* ship = edge(order, "shop@order::Order::state::Paid", "shop@order::Order::state::Shipped");
  ASSERT_NE(ship, nullptr);
  EXPECT_EQ((*ship)["title"], "ship is called in Desk::close, Desk::label, Desk::rush, Desk::sell");
  // the navigation of an interface, whose events no behaviour calls: its jumps say nothing more
  const auto web = draw("interfaces", "ST_Web");
  ASSERT_FALSE(web["edges"].empty());
  for (const auto& e : web["edges"]) EXPECT_FALSE(e.contains("title")) << e;
}

/// Where a machine starts is UML's filled dot and where it ends a bullseye, one for each final state; the states are
/// capsules (DS-442). The dot comes first, so the drawing flows down from it.
// @verifies VER-00260-1
TEST_F(TestStateView, TheMachineStartsAtADotAndEndsAtABullseyeForEachFinalStateAndItsStatesAreCapsules) {
  const auto ir = draw("states", "STM_Ticket");
  ASSERT_NE(node(ir, "shop@ends::Ticket::state::initial"), nullptr);
  EXPECT_EQ((*node(ir, "shop@ends::Ticket::state::initial"))["kind"], "initial");
  EXPECT_EQ(ir["nodes"][0]["id"], "shop@ends::Ticket::state::initial");
  EXPECT_NE(edge(ir, "shop@ends::Ticket::state::initial", "shop@ends::Ticket::state::Open"), nullptr);
  for (const std::string end : {"Closed", "Rejected"}) {
    const std::string id = "shop@ends::Ticket::state::final::" + end;
    ASSERT_NE(node(ir, id), nullptr) << end;
    EXPECT_EQ((*node(ir, id))["kind"], "final");
    EXPECT_NE(edge(ir, "shop@ends::Ticket::state::" + end, id), nullptr) << end;
  }
  EXPECT_EQ((*node(ir, "shop@ends::Ticket::state::Open"))["kind"], "state");
  for (const auto& n : ir["nodes"]) EXPECT_NE(n["label"], "start");  // the box that said "start" is gone
}

}  // namespace
