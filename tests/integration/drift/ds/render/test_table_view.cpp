// @verifies VER-00163-2
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "IrJson.hpp"
#include "drift/core/emit/JsonSink.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/core/render/Ir.hpp"
#include "drift/core/render/Svg.hpp"
#include "drift/core/render/Text.hpp"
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

/// A machine drawn as a table (DS-251), over tests/corpus/states: the order, its events down and its states across.
class TestTableView : public ::testing::Test {
 protected:
  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/states")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    json = drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:TB_Order");
    ir = nlohmann::json::parse(json);
  }

  /// The cell of an event under a state.
  nlohmann::json cell(const std::string& event, const std::string& state) const {
    const auto& columns = ir["table"]["columns"];
    for (const auto& row : ir["table"]["rows"]) {
      if (row["label"] != event) continue;
      for (std::size_t i = 0; i < columns.size(); ++i)
        if (columns[i] == state) return row["cells"][i];
    }
    return nullptr;
  }

  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  std::string json;
  nlohmann::json ir;
};

TEST_F(TestTableView, ATableDiagramIsATableOfTheEventsOfAMachineDownItsStatesAcrossAndWhereEachEventTakesEachState) {
  EXPECT_EQ(ir["table"]["corner"], "Order");
  EXPECT_EQ(ir["table"]["columns"], nlohmann::json::array({"Open", "Paid", "Shipped", "Cancelled"}));
  ASSERT_EQ(ir["table"]["rows"].size(), 3u);
  EXPECT_EQ(ir["table"]["rows"][0]["label"], "pay");
  EXPECT_EQ(ir["table"]["rows"][1]["label"], "ship");
  EXPECT_EQ(ir["table"]["rows"][2]["label"], "cancel");
  EXPECT_EQ(cell("pay", "Open")["text"], "Paid");
  EXPECT_EQ(cell("pay", "Open")["kind"], "jump");
  EXPECT_EQ(cell("pay", "Open")["title"], "pay takes Open to Paid");
  EXPECT_EQ(cell("cancel", "Paid")["text"], "Cancelled");
  // where the machine has no jump the cell is empty, and says nothing
  EXPECT_EQ(cell("pay", "Paid")["kind"], "none");
  EXPECT_EQ(cell("pay", "Paid")["text"], "");
  EXPECT_EQ(cell("pay", "Paid")["title"], "");
  // it is a table and nothing else: no boxes, no arrows
  EXPECT_TRUE(ir["nodes"].empty());
  EXPECT_TRUE(ir["edges"].empty());
}

// @verifies VER-00164-2
TEST_F(TestTableView, TheTableSaysWhoCallsEachEventAndTheCellInWhichABehaviourCallsOneAgainstTheMachine) {
  EXPECT_EQ(ir["table"]["rows"][0]["title"], "pay is called in Desk::rush, Desk::sell");
  // Desk::rush cancels an order that can only be Shipped: the machine has no jump there
  EXPECT_EQ(cell("cancel", "Shipped")["kind"], "against");
  EXPECT_EQ(cell("cancel", "Shipped")["text"], "Desk::rush");
  EXPECT_EQ(cell("cancel", "Shipped")["title"], "Desk::rush calls cancel when it can be Shipped: the machine has no jump here");
  EXPECT_EQ(cell("cancel", "Cancelled")["kind"], "none");  // nobody calls it there
}

TEST_F(TestTableView, TheTableIsDrawnAsSvgAndAsTextWithTheCellAgainstTheMachineMarked) {
  const auto doc = drift::core::render::IrDocument::parse(json);
  const std::string svg = drift::core::render::Svg(theme(), look().notation()).render(doc, 0);
  EXPECT_NE(svg.find("<g class=\"pr-cell pr-cell-head\"><rect"), std::string::npos);
  EXPECT_NE(svg.find(">Shipped</text>"), std::string::npos);
  EXPECT_NE(svg.find("<g class=\"pr-cell pr-cell-jump\"><title>pay takes Open to Paid</title>"), std::string::npos);
  EXPECT_NE(svg.find("<g class=\"pr-cell pr-cell-against\"><title>Desk::rush calls cancel when it can be Shipped"), std::string::npos);
  EXPECT_NE(svg.find("<title>pay is called in Desk::rush, Desk::sell</title>"), std::string::npos);  // on the heading of the row
  const std::string text = drift::core::render::Text(theme(), look().notation()).render(doc, false, 0);
  // each column its text and two cells of room each side, as the svg (DS-464)
  EXPECT_NE(text.find("  Order   \xE2\x94\x82 Open       \xE2\x94\x82 Paid       \xE2\x94\x82 Shipped       \xE2\x94\x82 Cancelled"),
            std::string::npos)
      << text;
  EXPECT_NE(text.find("  cancel  \xE2\x94\x82 Cancelled  \xE2\x94\x82 Cancelled  \xE2\x94\x82 ! Desk::rush  \xE2\x94\x82 \xC2\xB7"),
            std::string::npos)
      << text;
  // the grid a terminal view asks for holds the same table
  drift::core::emit::JsonSink sink(false, true);
  drift::core::render::Text(theme(), look().notation()).cells(doc, 0, sink);
  const auto cells = nlohmann::json::parse(sink.result());
  EXPECT_EQ(cells["rows"], 8);  // the headings and their rule, then three events, two lines each (DS-464)
  EXPECT_NE(cells["text"].get<std::string>().find("! Desk::rush"), std::string::npos);
}

TEST_F(TestTableView, ATableThatNamesNoMachineSaysSo) {
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::model::Model other{metamodel};
  drift::ds::bind::Binder binder(other, metamodel);
  binder.bind(parser.parseText("a.ds",
                               "package p {\n  module m {\n    class Thing { }\n  }\n}\n"
                               "diagram MX { kind: table\n include: p@m::Thing }\n"));
  drift::ds::check::CheckerFactory::make(other, metamodel)->run(binder.notes());
  const auto none = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(other, metamodel), "diagram:MX"));
  EXPECT_FALSE(none.contains("table"));
  EXPECT_NE(none["notice"].get<std::string>().find("No state machine selected"), std::string::npos);
}

// @verifies VER-00170-3
TEST_F(TestTableView, ATableWrittenWithRowsAndColumnsAnswersEachCell) {
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::model::Model other{metamodel};
  drift::ds::bind::Binder binder(other, metamodel);
  binder.bind(parser.parseText(
      "a.ds",
      "package p {\n"
      "  requirement REQ-00001-1 {\n    title: The thing shall count\n    status: approved\n"
      "    verification VER-00001-1 {\n      title: Tests count\n      status: approved\n      method: review\n    }\n  }\n"
      "  requirement REQ-00002-1 {\n    title: The thing shall rest\n    status: draft\n  }\n"
      "  module m {\n    class Thing {\n      @requirement REQ-00001-1\n    }\n  }\n}\n"
      "diagram TB {\n  kind: table\n  for requirement r in p\n  column requirement: r.id\n  column says: r.title\n"
      "  column proved: v where v verifies r\n  column kept: holds c satisfies r\n}\n"
      "diagram TD {\n  kind: table\n  for requirement r in p\n  where r.status = \"draft\"\n  column requirement: r.id\n}\n"));
  drift::ds::check::CheckerFactory::make(other, metamodel)->run(binder.notes());
  const auto t = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(other, metamodel), "diagram:TB"))["table"];
  EXPECT_EQ(t["corner"], "requirement");
  EXPECT_EQ(t["columns"], (std::vector<std::string>{"says", "proved", "kept"}));
  ASSERT_EQ(t["rows"].size(), 2u);
  EXPECT_EQ(t["rows"][0]["label"], "REQ-00001-1");
  EXPECT_EQ(t["rows"][0]["cells"][0]["text"], "The thing shall count");
  EXPECT_EQ(t["rows"][0]["cells"][1]["text"], "VER-00001-1");
  EXPECT_EQ(t["rows"][0]["cells"][2]["text"], "yes");
  EXPECT_EQ(t["rows"][1]["cells"][1]["kind"], "none");
  EXPECT_EQ(t["rows"][1]["cells"][2]["text"], "no");
  EXPECT_EQ(t["rows"][1]["cells"][2]["kind"], "against");
  // a filter reads a field of the row: only the drafts
  const auto drafts = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(other, metamodel), "diagram:TD"))["table"];
  ASSERT_EQ(drafts["rows"].size(), 1u);
  EXPECT_EQ(drafts["rows"][0]["label"], "REQ-00002-1");
}

/// Each row of a machine's table carries the operation its event names (DS-921): a page that lights the operation lights
/// the row.
// @verifies VER-01573-1
TEST_F(TestTableView, EachRowOfAMachinesTableCarriesTheOperationItsEventNames) {
  ASSERT_EQ(ir["table"]["rows"].size(), 3u);
  EXPECT_EQ(ir["table"]["rows"][0]["id"], "shop@order::Order::pay");
  EXPECT_EQ(ir["table"]["rows"][1]["id"], "shop@order::Order::ship");
  EXPECT_EQ(ir["table"]["rows"][2]["id"], "shop@order::Order::cancel");
  const std::string svg = drift::core::render::Svg(theme(), look().notation()).render(drift::core::render::IrDocument::parse(json), 0);
  EXPECT_NE(svg.find("data-id=\"shop@order::Order::pay\""), std::string::npos) << "the drawing carries it";
}

/// Each row of a written table carries what its first for binds (DS-921); a row that binds nothing carries nothing.
// @verifies VER-01573-1
TEST_F(TestTableView, EachRowOfAWrittenTableCarriesTheEntityItsFirstForBinds) {
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::model::Model other{metamodel};
  drift::ds::bind::Binder binder(other, metamodel);
  binder.bind(
      parser.parseText("a.ds",
                       "package p {\n"
                       "  requirement REQ-00001-1 {\n    title: The thing shall count\n    status: approved\n  }\n"
                       "  requirement REQ-00002-1 {\n    title: The thing shall rest\n    status: draft\n  }\n}\n"
                       "diagram TB {\n  kind: table\n  for requirement r in p\n  column requirement: r.id\n  column says: r.title\n}\n"));
  drift::ds::check::CheckerFactory::make(other, metamodel)->run(binder.notes());
  const auto t = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(other, metamodel), "diagram:TB"))["table"];
  ASSERT_EQ(t["rows"].size(), 2u);
  EXPECT_EQ(t["rows"][0]["id"], "REQ-00001-1");
  EXPECT_EQ(t["rows"][1]["id"], "REQ-00002-1");
}

/// A where that asks a field of the row to equal a text (DS-940): the rows that read so, and none when nothing does,
/// over the whole model and inside a box, read from the evaluation's index over that field.
// @verifies VER-00170-3
TEST_F(TestTableView, AWhereThatAsksAFieldToEqualATextKeepsTheRowsThatReadSoOverTheWholeModel) {
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::model::Model other{metamodel};
  drift::ds::bind::Binder binder(other, metamodel);
  binder.bind(parser.parseText(
      "a.ds",
      "package p {\n"
      "  requirement REQ-00001-1 {\n    title: The thing shall count\n    status: approved\n  }\n"
      "  requirement REQ-00002-1 {\n    title: The thing shall rest\n    status: draft\n  }\n"
      "  requirement REQ-00003-1 {\n    title: The thing shall wait\n    status: draft\n  }\n}\n"
      "diagram TD {\n  kind: table\n  for requirement r\n  where r.status = \"draft\"\n  column requirement: r.id\n}\n"
      "diagram TB {\n  kind: table\n  for requirement r in p\n  where r.status = \"draft\"\n  column requirement: r.id\n}\n"
      "diagram TA {\n  kind: table\n  for requirement r\n  where r.status = \"approved\"\n  column requirement: r.id\n}\n"
      "diagram TN {\n  kind: table\n  for requirement r\n  where r.title = \"The thing shall sleep\"\n  column requirement: r.id\n}\n"));
  drift::ds::check::CheckerFactory::make(other, metamodel)->run(binder.notes());
  const auto rows = [&](const std::string& name) {
    std::vector<std::string> out;
    const auto t =
        nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(other, metamodel), "diagram:" + name))["table"];
    for (const auto& row : t["rows"]) out.push_back(row["label"].get<std::string>());
    return out;
  };
  EXPECT_EQ(rows("TD"), (std::vector<std::string>{"REQ-00002-1", "REQ-00003-1"}));
  EXPECT_EQ(rows("TB"), (std::vector<std::string>{"REQ-00002-1", "REQ-00003-1"}));
  EXPECT_EQ(rows("TA"), (std::vector<std::string>{"REQ-00001-1"}));
  EXPECT_TRUE(rows("TN").empty());
}

/// A column reads the same terms as a rule (DS-437): name(x), id(x) and kind(x) say what the entity of the row is.
// @verifies VER-00270-1
TEST_F(TestTableView, AColumnReadsWhatTheEntityOfTheRowIsAsARuleDoes) {
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::model::Model other{metamodel};
  drift::ds::bind::Binder binder(other, metamodel);
  binder.bind(parser.parseText(
      "a.ds",
      "package p {\n  module m {\n    class Cart {\n    }\n    enum Status { Open }\n  }\n}\n"
      "diagram TK {\n  kind: table\n  for class c in p\n  column entity: name(c)\n  column is: kind(c)\n  column identity: id(c)\n}\n"));
  drift::ds::check::CheckerFactory::make(other, metamodel)->run(binder.notes());
  for (const auto& f : other.findings()) EXPECT_NE(f.code, "E-SYNTAX") << f.message;
  const auto t = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(other, metamodel), "diagram:TK"))["table"];
  EXPECT_EQ(t["corner"], "entity");
  EXPECT_EQ(t["columns"], (std::vector<std::string>{"is", "identity"}));
  ASSERT_EQ(t["rows"].size(), 1u);
  EXPECT_EQ(t["rows"][0]["label"], "Cart");
  EXPECT_EQ(t["rows"][0]["cells"][0]["text"], "class");
  EXPECT_EQ(t["rows"][0]["cells"][1]["text"], "p@m::Cart");
}

/// The SVG measures a cell by its characters, as the terminal does (DS-466): a column of ≠ is as wide as one of as many
/// letters, though UTF-8 writes each ≠ in three bytes, and a cell wraps at forty characters, not forty bytes.
// @verifies VER-00170-3
TEST(TestTableSvg, ACellIsMeasuredByItsCharactersNotItsBytes) {
  const auto table = [](const std::string& cell) {
    return drift::core::render::IrDocument::parse(
        R"({"ir":1,"kind":"table","title":"TB","nodes":[],"edges":[],"table":{"corner":"x","columns":["c"],"rows":[{"label":"r","title":"","cells":[{"text":")" +
        cell + R"(","kind":"jump","title":""}]}]}})");
  };
  const auto widthOf = [](const std::string& svg) {
    const auto at = svg.find("width=\"");
    return std::stoi(svg.substr(at + 7));
  };
  const drift::core::render::Svg svg(theme(), look().notation());
  EXPECT_EQ(widthOf(svg.render(table("\u2260\u2260\u2260\u2260"), 0)), widthOf(svg.render(table("aaaa"), 0)));
  // thirty ≠ and a word: thirty-five characters fit one line of forty, though they are ninety-odd bytes
  std::string many;
  for (int i = 0; i < 30; ++i) many += "\u2260";
  EXPECT_NE(svg.render(table(many + " word"), 0).find("\u2260 word</text>"), std::string::npos);
}

}  // namespace
