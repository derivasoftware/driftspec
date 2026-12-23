// @verifies VER-00155-2
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "IrJson.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/core/render/Ir.hpp"
#include "drift/core/render/Svg.hpp"
#include "drift/core/render/Text.hpp"
#include "drift/core/theme/Theme.hpp"
#include "drift/ds/axis/Cut.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/query/Filter.hpp"
#include "drift/ds/render/IrExport.hpp"
#include "drift/ds/render/Look.hpp"
#include "drift/ds/render/TourProjector.hpp"

namespace {

/// The style the drawings are written in, made once for the file (DS-393).
// built on first use, not when the executable starts: a test reaches the theme only if it uses it (DS-473)
const drift::ds::render::Look& look() {
  static const drift::ds::render::Look built;
  return built;
}
const drift::core::theme::Theme& theme() { return look().theme(); }

/// A tour (DS-245): one drawing that holds the boxes that take part in a behaviour and the sequence between
/// them, on one cut. Over tests/corpus/cut, a purchase with its detail, and tests/corpus/levels, the same purchase
/// written between the boxes.
class TestTour : public ::testing::Test {
 protected:
  void SetUp() override {
    load(detail, "cut");
    load(written, "levels");
  }

  void load(drift::ds::model::Model& model, const std::string& corpus) const {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/" + corpus)) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  std::string ir(const drift::ds::model::Model& model, const std::string& name) const {
    return drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:" + name);
  }

  /// The boxes of the part that draws who takes part.
  static std::set<std::string> boxes(const nlohmann::json& tour) {
    std::set<std::string> out;
    for (const auto& n : tour["nodes"])
      if (n["part"] == "boxes" && n["kind"] == "box") out.insert(n["id"].get<std::string>());
    return out;
  }

  /// What the lifelines of the sequence part stand for, without whoever asks.
  static std::set<std::string> lifelines(const nlohmann::json& tour) {
    std::set<std::string> out;
    for (const auto& n : tour["nodes"]) {
      const std::string id = n["id"];
      if (n["part"] == "sequence" && n["kind"] == "lifeline" && id != "caller") out.insert(id.substr(0, id.find('|')));
    }
    return out;
  }

  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model detail{metamodel};
  drift::ds::model::Model written{metamodel};
};

TEST_F(TestTour, ATourIsOneDrawingOfTwoPartsTheBoxesAndTheSequence) {
  const auto tour = nlohmann::json::parse(ir(detail, "TOUR_Packages"));
  EXPECT_EQ(tour["parts"], nlohmann::json({"boxes", "sequence"}));  // in the order they are drawn
  for (const char* list : {"nodes", "edges"})
    for (const auto& item : tour[list]) EXPECT_TRUE(item["part"] == "boxes" || item["part"] == "sequence");  // each says which it is of
}

TEST_F(TestTour, EachLifelineOfTheSequenceIsOneBoxOfTheOtherPart) {
  for (const char* name : {"TOUR_Packages", "TOUR_Modules"}) {
    const auto tour = nlohmann::json::parse(ir(detail, name));
    EXPECT_EQ(boxes(tour), lifelines(tour)) << name;
  }
  // on a cut, who takes part is the tour's own box and the boxes it calls into, no further (DS-944)
  EXPECT_EQ(boxes(nlohmann::json::parse(ir(detail, "TOUR_Packages"))), (std::set<std::string>{"shop@sales", "shop@shell"}));
}

TEST_F(TestTour, TheBoxesAreJoinedByTheRelationsBetweenThem) {
  const auto packages = nlohmann::json::parse(ir(detail, "TOUR_Packages"));
  std::multiset<std::string> shellToSales;
  for (const auto& e : packages["edges"])
    if (e["part"] == "boxes" && e["from"] == "shop@shell" && e["to"] == "shop@sales") shellToSales.insert(e["kind"].get<std::string>());
  EXPECT_EQ(shellToSales, (std::multiset<std::string>{"dependency"}));  // the shell uses the sales
  // and with no cut, every box the scenario names, with the bonds between them: a structural one and a use
  const auto purchase = nlohmann::json::parse(ir(written, "TOUR_Purchase"));
  std::multiset<std::string> salesToWarehouse;
  for (const auto& e : purchase["edges"])
    if (e["part"] == "boxes" && e["from"] == "shop@sales" && e["to"] == "shop@warehouse")
      salesToWarehouse.insert(e["kind"].get<std::string>());
  EXPECT_EQ(salesToWarehouse, (std::multiset<std::string>{"association", "dependency"}));
}

TEST_F(TestTour, TheSequencePartIsTheSequenceDiagramOfTheSameFields) {
  const auto labels = [](const nlohmann::json& drawing, const std::string& part) {
    std::vector<std::string> out;
    for (const auto& e : drawing["edges"])
      if (part.empty() || e["part"] == part) out.push_back(e["label"].get<std::string>());
    return out;
  };
  // with no cut, the sequence diagram of the same fields
  EXPECT_EQ(labels(nlohmann::json::parse(ir(written, "TOUR_Purchase")), "sequence"),
            labels(nlohmann::json::parse(ir(written, "SEQ_Written")), ""));
  // on a cut it stops at the edge of its own box (DS-944): here the only call goes out of the shell, so it is the
  // sequence that follows no call, and not the one that follows them all
  EXPECT_EQ(labels(nlohmann::json::parse(ir(detail, "TOUR_Modules")), "sequence"),
            labels(nlohmann::json::parse(ir(detail, "SEQ_AsWritten")), ""));
  EXPECT_NE(labels(nlohmann::json::parse(ir(detail, "TOUR_Modules")), "sequence"),
            labels(nlohmann::json::parse(ir(detail, "SEQ_Modules")), ""));
}

TEST_F(TestTour, OnACutATourStopsAtTheEdgeOfItsOwnBox) {
  // a call into another closed box is drawn, and says what it expands to, but is not followed: what that box does
  // inside, and whom it calls, belongs to a tour of its own (DS-944)
  for (const char* name : {"TOUR_Modules", "TOUR_Packages"}) {
    const auto tour = nlohmann::json::parse(ir(detail, name));
    bool sell = false;
    for (const auto& e : tour["edges"]) {
      if (e["part"] != "sequence" || e["label"] != "Desk::sell(item)") continue;
      sell = true;
      const std::string title = e.value("title", "");
      EXPECT_NE(title.find("expands to: Desk::sell"), std::string::npos) << name;
      EXPECT_EQ(title.find("expanded below"), std::string::npos) << name;
    }
    EXPECT_TRUE(sell) << name;
    EXPECT_EQ(lifelines(tour).count("shop@warehouse"), 0u) << name;
    EXPECT_EQ(lifelines(tour).count("shop@bank"), 0u) << name;
  }
}

TEST_F(TestTour, ABoxNamedInAScenarioTakesPartAsOneBoxWithNoCutWritten) {
  const auto tour = nlohmann::json::parse(ir(written, "TOUR_Purchase"));  // a scenario of the use case, and no close:
  EXPECT_EQ(boxes(tour), (std::set<std::string>{"shop@bank", "shop@sales", "shop@shell", "shop@warehouse"}));
  EXPECT_EQ(boxes(tour), lifelines(tour));
  bool joined = false;
  for (const auto& e : tour["edges"]) joined = joined || (e["part"] == "boxes" && e["from"] == "shop@sales" && e["to"] == "shop@warehouse");
  EXPECT_TRUE(joined);
}

TEST_F(TestTour, AnUnfoldOpensACallPastTheEdgeAndDepthCountsOnlyInsideTheBox) {
  // the call out of the shell into the sales: not followed on the cut alone, nor with any depth: written, and followed
  // once an unfold: names it, an explicit request to open it (DS-944)
  const std::string sell = "shop@sales@desk::Desk::sell";
  drift::ds::model::Entity tour = *detail.find("diagram:TOUR_Modules");
  EXPECT_FALSE(drift::ds::axis::Cut(detail, metamodel, tour).follows(sell, 3));
  tour.fields["depth"] = "3";
  EXPECT_FALSE(drift::ds::axis::Cut(detail, metamodel, tour).follows(sell, 3));
  tour.fields["unfold"] = "shop@sales";
  EXPECT_TRUE(drift::ds::axis::Cut(detail, metamodel, tour).follows(sell, 3));
  // and a sequence of the same fields, which is no tour, follows it as it did
  drift::ds::model::Entity sequence = *detail.find("diagram:TOUR_Modules");
  sequence.fields["kind"] = "sequence";
  EXPECT_TRUE(drift::ds::axis::Cut(detail, metamodel, sequence).follows(sell, 3));
}

TEST_F(TestTour, DepthCountsTheCallsInsideTheTourOwnBoxAndNoCallPastItsEdge) {
  // the sale, a tour of the desk with the package as its box: the desk calls the till inside the sales, the till its
  // ledger, and the desk the warehouse's counter, past the edge. depth: 1 opens one call inside the box (the till's
  // charge) and not the next (the ledger), depth: 2 opens both; the counter stays shut at any depth, and with the
  // module as the box, the till is past the edge too (DS-944, the inner half of the depth rule)
  const std::string charge = "shop@sales@till::Till::charge", record = "shop@sales@till::Ledger::record",
                    take = "shop@warehouse@counter::take";
  drift::ds::model::Entity sale = *detail.find("diagram:TOUR_Modules");
  sale.fields["include"] = "shop@sales@desk::Desk::sell";
  sale.fields["close"] = "package";
  sale.fields["depth"] = "1";
  {
    const drift::ds::axis::Cut cut(detail, metamodel, sale);
    EXPECT_TRUE(cut.follows(charge, 1));   // one call inside the box: opened
    EXPECT_FALSE(cut.follows(record, 0));  // the next: depth is spent
    EXPECT_FALSE(cut.follows(take, 1));    // past the edge: shut
  }
  sale.fields["depth"] = "2";
  {
    const drift::ds::axis::Cut cut(detail, metamodel, sale);
    EXPECT_TRUE(cut.follows(charge, 2));
    EXPECT_TRUE(cut.follows(record, 1));  // two calls inside the box: both opened
    EXPECT_FALSE(cut.follows(take, 2));
  }
  sale.fields["close"] = "module";
  EXPECT_FALSE(drift::ds::axis::Cut(detail, metamodel, sale).follows(charge, 2));  // the till's module is past the desk's edge
}

TEST_F(TestTour, DrawnDepthOpensTheCallInsideTheBoxOneLevelAtATime) {
  // the same sale drawn end to end: the walker spends a level on each call it opens. At depth 0 the till's charge is
  // drawn as a call and not opened; at depth 1 it is, and its call out to the bank's gateway is drawn. The counter's
  // take, past the edge, is drawn as a call at both (that it is never opened is the test above: on a package drawing
  // its insides are calls within one box, which draw nothing) (DS-944)
  drift::ds::model::Entity sale = *detail.find("diagram:TOUR_Modules");
  sale.fields["include"] = "shop@sales@desk::Desk::sell";
  sale.fields["close"] = "package";
  const auto calls = [&](const std::string& depth) {
    sale.fields["depth"] = depth;
    std::set<std::string> out;
    for (const auto& e : drift::ds::render::TourProjector(detail, metamodel).project(sale).edges)
      if (e.part == "sequence") out.insert(e.label);
    return out;
  };
  const std::set<std::string> shut = calls("0"), open = calls("1");
  EXPECT_FALSE(shut.count("gateway::pay(amount)"));
  EXPECT_TRUE(open.count("gateway::pay(amount)"));
  EXPECT_TRUE(shut.count("counter::take(item)"));
  EXPECT_TRUE(open.count("counter::take(item)"));
}

TEST_F(TestTour, TheQueryShowsWhoTakesPart) {
  const auto filter = drift::ds::query::FilterFactory::of(metamodel, *detail.find("diagram:TOUR_Packages"));
  EXPECT_EQ(filter->select(detail), (std::set<std::string>{"shop@sales", "shop@shell"}));
}

TEST_F(TestTour, ItsPartsAreDrawnSideBySideAndOneUnderTheOtherWhenTheWidthAsksForIt) {
  // the tour of the high level: four boxes, wide enough for 600 not to hold both parts side by side
  const auto doc = drift::core::render::IrDocument::parse(ir(written, "TOUR_Purchase"));
  const std::string wide = drift::core::render::Svg(theme(), look().notation()).render(doc);
  EXPECT_NE(wide.find("data-part=\"boxes\""), std::string::npos);
  const auto sequence = wide.find("data-part=\"sequence\"");
  ASSERT_NE(sequence, std::string::npos);
  EXPECT_NE(wide.rfind(" y=\"0\" ", sequence), std::string::npos);  // beside the boxes: at the top
  const std::string narrow = drift::core::render::Svg(theme(), look().notation()).render(doc, 600);
  const auto under = narrow.find("data-part=\"sequence\"");
  ASSERT_NE(under, std::string::npos);
  EXPECT_NE(narrow.rfind("x=\"0\" y=\"", under), std::string::npos);  // under them: at the left, further down
  EXPECT_EQ(narrow.substr(narrow.rfind("x=\"0\" y=\"", under), 14).find("y=\"0\""), std::string::npos);
}

TEST_F(TestTour, InATerminalTheBoxesComeAboveTheSequence) {
  const std::string text = drift::core::render::Text(theme(), look().notation())
                               .render(drift::core::render::IrDocument::parse(ir(detail, "TOUR_Packages")), false);
  const auto box = text.find("P sales"), lifeline = text.find("caller");
  ASSERT_NE(box, std::string::npos);
  ASSERT_NE(lifeline, std::string::npos);
  EXPECT_LT(box, lifeline);
}

}  // namespace
