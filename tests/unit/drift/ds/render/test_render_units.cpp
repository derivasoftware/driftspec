#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "IrJson.hpp"
#include "drift/core/emit/JsonSink.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/core/render/Ir.hpp"
#include "drift/core/render/Layout.hpp"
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

using drift::core::render::IrDocument;

/// Each piece of the drawing on its own (DS-186): the IR a diagram exports, the document it parses
/// into, the metrics of each surface, and the two drawings.

const char* const kIr = R"({"ir":1,"title":"T","nodes":[{"id":"p@m::A","kind":"box","label":"A","classifier":"class"},)"
                        R"({"id":"p@m::B","kind":"box","label":"B","classifier":"class"}],)"
                        R"("edges":[{"from":"p@m::A","to":"p@m::B","kind":"dependency","label":"uses"},)"
                        R"({"from":"p@m::A","to":"p@m::B","kind":"dependency","label":"calls"}]})";

TEST(TestIrExport, ItListsTheDiagramsAndExportsEachAsItsIr) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(parser.parseText("a.ds",
                               "package p {\n  module m {\n    class A {\n      - b: B\n    }\n    class B { }\n  }\n}\n"
                               "diagram CL_M {\n  kind: class\n  include: p@m::*\n}\n"));
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  const drift::ds::render::IrExport ir(model, metamodel);
  EXPECT_EQ(ir.diagrams(), (std::vector<std::string>{"diagram:CL_M"}));
  const auto json = nlohmann::json::parse(drift::ds::test::irJson(ir, "diagram:CL_M"));
  std::set<std::string> ids;
  for (const auto& n : json["nodes"]) ids.insert(n["id"].get<std::string>());
  EXPECT_TRUE(ids.count("p@m::A") && ids.count("p@m::B"));
}

TEST(TestIrDocument, ItParsesItsContractAndBundlesRelationsThatDifferOnlyInText) {
  const IrDocument doc = IrDocument::parse(kIr);
  EXPECT_EQ(doc.title, "T");
  ASSERT_EQ(doc.nodes.size(), 2u);
  ASSERT_EQ(doc.edges.size(), 2u);
  const IrDocument one = doc.bundled();
  ASSERT_EQ(one.edges.size(), 1u);  // same ends and kind: drawn once
  EXPECT_NE(one.edges[0].label.find("uses"), std::string::npos);
  EXPECT_NE(one.edges[0].label.find("calls"), std::string::npos);
}

TEST(TestMetrics, AScreenCellIsOneCharacterWhereAPixelTableIsWider) {
  const auto svg = drift::core::render::Metrics::svg(theme().measures(drift::core::theme::Sink::svg));
  const auto text = drift::core::render::Metrics::text(theme().measures(drift::core::theme::Sink::text));
  EXPECT_EQ(text.CHAR_W, 1);
  EXPECT_EQ(text.LINE_H, 1);
  EXPECT_GT(svg.CHAR_W, text.CHAR_W);
  EXPECT_GT(svg.LINE_H, text.LINE_H);
}

TEST(TestSvg, AnSvgOfTheDocumentWithEveryBox) {
  const std::string svg = drift::core::render::Svg(theme(), look().notation()).render(IrDocument::parse(kIr), 0);
  EXPECT_NE(svg.find("<svg"), std::string::npos);
  EXPECT_NE(svg.find(">A<"), std::string::npos);
  EXPECT_NE(svg.find(">B<"), std::string::npos);
}

TEST(TestText, TheDocumentInBoxCharactersAndAsCells) {
  const drift::core::render::Text text(theme(), look().notation());
  const std::string drawn = text.render(IrDocument::parse(kIr), false, 0);
  EXPECT_NE(drawn.find('A'), std::string::npos);
  EXPECT_NE(drawn.find('B'), std::string::npos);
  EXPECT_EQ(drawn.find("\x1b["), std::string::npos);  // no colour unless asked
  drift::core::emit::JsonSink sink(false, true);
  text.cells(IrDocument::parse(kIr), 0, sink);
  const auto cells = nlohmann::json::parse(sink.result());
  EXPECT_FALSE(cells.empty());
}

const char* const kParts = R"({"ir":1,"title":"T","parts":["boxes","again"],)"
                           R"("nodes":[{"id":"p@m::A","kind":"box","label":"A","classifier":"class","part":"boxes"},)"
                           R"({"id":"p@m::A","kind":"box","label":"A","classifier":"class","part":"again"},)"
                           R"({"id":"p@m::B","kind":"box","label":"B","classifier":"class","part":"again"}],)"
                           R"("edges":[{"from":"p@m::A","to":"p@m::B","kind":"dependency","part":"again"}]})";

TEST(TestIrDocument, ADocumentMadeOfPartsGivesEachAsADocumentOfItsOwn) {
  const IrDocument doc = IrDocument::parse(kParts);
  EXPECT_EQ(doc.parts, (std::vector<std::string>{"boxes", "again"}));
  EXPECT_EQ(doc.part("boxes").nodes.size(), 1u);
  EXPECT_EQ(doc.part("again").nodes.size(), 2u);  // the same entity may be drawn in two parts
  EXPECT_EQ(doc.part("again").edges.size(), 1u);
  EXPECT_TRUE(doc.part("boxes").edges.empty());
  EXPECT_NE(doc.part("boxes").title, doc.part("again").title);  // each its own identity
}

TEST(TestSvg, ADocumentMadeOfPartsIsOneSvgThatHoldsOneForEachPart) {
  const std::string svg = drift::core::render::Svg(theme(), look().notation()).render(IrDocument::parse(kParts));
  EXPECT_EQ(svg.find("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox="), 0u);
  EXPECT_NE(svg.find("data-part=\"boxes\""), std::string::npos);
  EXPECT_NE(svg.find("data-part=\"again\""), std::string::npos);
}

TEST(TestText, ADocumentMadeOfPartsIsDrawnOnePartUnderTheOther) {
  const IrDocument doc = IrDocument::parse(kParts);
  const std::string text = drift::core::render::Text(theme(), look().notation()).render(doc, false);
  const auto first = text.find("C A");
  ASSERT_NE(first, std::string::npos);
  EXPECT_NE(text.find("C A", first + 1), std::string::npos);  // the same box twice: once for each part
  drift::core::emit::JsonSink sink(false, true);
  drift::core::render::Text(theme(), look().notation()).cells(doc, 0, sink);
  EXPECT_NE(sink.result().find("\"rows\""), std::string::npos);
}

/// What the terminal drawing draws with is read from the theme (DS-393): its cells and each role's colour.
TEST(TestTextPen, ItReadsItsMetricsAndColoursFromTheTheme) {
  const drift::core::render::TextPen pen(theme());
  EXPECT_EQ(pen.M.CHAR_W, theme().measures(drift::core::theme::Sink::text).advance);
  EXPECT_EQ(pen.type, theme().sgr(drift::core::theme::Role::type));
  EXPECT_EQ(pen.changeMarkOf("renamed").mark, std::string(">"));
  EXPECT_EQ(pen.changeMarkOf("renamed").colour, theme().sgr(drift::core::theme::Role::renamed));
  EXPECT_EQ(pen.changeMarkOf("anything else").mark, std::string("~"));
  EXPECT_EQ(pen.cellColours, theme().cellColours());
  // a badge in its kind's colour (DS-441): an abstract class its own, a classifier the palette does not name the badge's
  EXPECT_EQ(pen.badgeColour("interface", false), theme().badges().at("interface"));
  EXPECT_EQ(pen.badgeColour("dataclass", false), theme().badges().at("dataclass"));
  EXPECT_EQ(pen.badgeColour("", true), theme().abstractBadge());
  EXPECT_EQ(pen.badgeColour("verification", false), theme().badges().at("verification"));
  EXPECT_EQ(pen.badgeColour("struct", false), theme().sgr(drift::core::theme::Role::badge));
}

}  // namespace
