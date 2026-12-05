#include <gtest/gtest.h>

#include <string>

#include "drift/ds/api/Api.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

/// A syntax error at a form brought from code or from PlantUML, as ds check reports it (DS-853, VER-00787-1).
class TestSyntaxHints : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;

  std::string check(const std::string& text) const { return drift::ds::api::Api(metamodel).check({{"a.ds", text}}); }

  /// A module store of a package shop, with a class Stock, a class Cart and these lines after them.
  static std::string shop(const std::string& lines) {
    return "package shop {\n  module store {\n    class Stock {\n      + has(item: string) -> bool\n    }\n    class Cart {\n"
           "      - stock: Stock\n      + add(item: string) -> bool\n    }\n" +
           lines + "  }\n}\n";
  }
};

TEST_F(TestSyntaxHints, ACallWrittenAsCodeIsToldHowACallIsWritten) {
  const std::string report = check(shop("    sequence Cart::add {\n      ok = stock.has(item)\n      return ok\n    }\n"));
  EXPECT_NE(report.find("E-SYNTAX"), std::string::npos) << report;
  EXPECT_NE(report.find("a call is written self -> stock.has(item) -> ok"), std::string::npos) << report;
}

TEST_F(TestSyntaxHints, AnErrorAtTheBraceOfASequenceIsToldOnTheLineInsideIt) {
  const std::string report = check(shop("    sequence Cart::add {\n      stock.has(item)\n      return true\n    }\n"));
  EXPECT_NE(report.find(R"("column":7,"file":"a.ds","line":11)"), std::string::npos) << report;
  EXPECT_NE(report.find("unexpected `stock.has(item)` in a sequence; a call is written"), std::string::npos) << report;
}

// M39 (DS-877): a sequence the parser gives up on whole is told on its first line, in a sequence, not in the module
TEST_F(TestSyntaxHints, ASequenceTheParserGivesUpOnWholeIsToldInsideIt) {
  const std::string report =
      check(shop("    sequence Cart::add {\n      if stock.has(item) {\n        stock.take(item)\n      }\n    }\n"));
  EXPECT_NE(report.find(R"("column":7,"file":"a.ds","line":11)"), std::string::npos) << report;
  EXPECT_NE(report.find("unexpected `if stock.has(item) {` in a sequence; a choice in a sequence is written alt"), std::string::npos)
      << report;
  EXPECT_EQ(report.find("in a module"), std::string::npos) << report;
}

// review of !596: a block whose first line is right and a later one wrong is told on the wrong line, never the first
TEST_F(TestSyntaxHints, ABlockWhoseFirstLineIsRightIsToldOnTheLineThatIsWrong) {
  const std::string report =
      check(shop("    sequence Cart::add {\n      self -> stock.has(item) -> ok\n      if ok {\n      }\n      return ok\n    }\n"));
  EXPECT_NE(report.find(R"("column":7,"file":"a.ds","line":12)"), std::string::npos) << report;
  EXPECT_NE(report.find("unexpected `if ok {` in a sequence"), std::string::npos) << report;
  EXPECT_EQ(report.find("self -> stock.has(item) -> ok`"), std::string::npos) << report;  // the right line is never named
  EXPECT_EQ(report.find(R"("file":"a.ds","line":11)"), std::string::npos) << report;
}

// an empty block, or a brace that ends no block of a kind, is told where the parser stopped, as before
TEST_F(TestSyntaxHints, ABraceOfNoKindIsToldWhereTheParserStopped) {
  const std::string report = check(shop("    weather Cart {\n      sunny\n    }\n"));
  EXPECT_EQ(report.find(R"("file":"a.ds","line":11)"), std::string::npos) << report;
}

TEST_F(TestSyntaxHints, AnErrorInARuleSaysItIsInARuleAndHowToCompare) {
  const std::string report = check(shop("    rule r {\n      for class c in shop@store\n      holds name(c) == \"Cart\"\n    }\n"));
  EXPECT_NE(report.find("in a rule; compare with one ="), std::string::npos) << report;
  EXPECT_EQ(report.find("in a module"), std::string::npos) << report;
}

TEST_F(TestSyntaxHints, APlantUmlTransitionIsToldHowAStateMachineIsWritten) {
  const std::string report = check(shop("    state Cart {\n      Open --> Paid : pay\n    }\n"));
  EXPECT_NE(report.find("a state machine writes initial Open, Open -> Paid on pay, and final Paid"), std::string::npos) << report;
}

TEST_F(TestSyntaxHints, AnImportIsToldThereIsNone) {
  const std::string report = check("import shop.store\n" + shop(""));
  EXPECT_NE(report.find("there is no import"), std::string::npos) << report;
}

TEST_F(TestSyntaxHints, AStrayBraceAtTheEndOfAFileIsNotShownAWholeFile) {  // review of !563
  const std::string report = check(shop("") + "}\n");
  EXPECT_NE(report.find("E-SYNTAX"), std::string::npos) << report;
  EXPECT_EQ(report.find("a file holds packages and diagrams"), std::string::npos) << report;
}

TEST_F(TestSyntaxHints, AFileThatParsesHasNoHint) {
  const std::string report = check(shop("    sequence Cart::add {\n      self -> stock.has(item) -> ok\n      return ok\n    }\n"));
  EXPECT_EQ(report.find("E-SYNTAX"), std::string::npos) << report;
}

}  // namespace
