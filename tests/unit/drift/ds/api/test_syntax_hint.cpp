#include <gtest/gtest.h>

#include <string>

#include "drift/ds/api/SyntaxHint.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

using drift::ds::api::SyntaxHint;

/// The hint for a file of one line, with the error on it, placed `where`.
std::string hint(const std::string& line, const std::string& where = "in a module") { return SyntaxHint::of("  " + line + "\n", 1, where); }

/// What to write instead of a form brought from code or from PlantUML (DS-853, VER-00787-1).
class TestSyntaxHint : public ::testing::Test {};

TEST_F(TestSyntaxHint, TheTopOfAFileTakesPackagesAndDiagramsAndNoImport) {
  EXPECT_EQ(hint("import shop.store", "at the top of the file"),
            "; there is no import: write a name of another package whole, as shop@store::Cart");
  EXPECT_EQ(hint("pakage shop {", "unexpected `pakage` at the top of the file"),
            "; a file holds packages and diagrams: package shop { module store { class Cart { } } }");
  EXPECT_EQ(hint("class Cart {", "at the top of the file"), hint("pakage shop {", "at the top of the file"));
}

TEST_F(TestSyntaxHint, AStrayBraceOrALoneWordAtTheTopOfAFileHasNoHint) {  // review of !563
  EXPECT_EQ(hint("}", "at the top of the file"), "");
  EXPECT_EQ(hint("foo", "at the top of the file"), "");
}

TEST_F(TestSyntaxHint, ACallWrittenAsCodeIsShownWithItsArrows) {
  const std::string call = "; a call is written self -> stock.has(item) -> ok";
  EXPECT_EQ(hint("stock.has(item)"), call);
  EXPECT_EQ(hint("ok = stock.has(item)"), call);
  EXPECT_EQ(hint("self.stock.has(item) -> ok"), call);
  EXPECT_EQ(hint("self -> stock.has(item) -> ok"), "");  // the call as it is written: no hint
}

TEST_F(TestSyntaxHint, AChoiceAndATransitionAreShownAsDriftSpecWritesThem) {
  EXPECT_EQ(hint("if the item is in stock {", "in a sequence"), "; a choice in a sequence is written alt <condition> { ... } else { ... }");
  EXPECT_EQ(hint("} else {", "in a sequence"), hint("if x {", "in a sequence"));
  EXPECT_EQ(hint("Open --> Paid : pay", "in a state machine"),
            "; a state machine writes initial Open, Open -> Paid on pay, and final Paid");
  EXPECT_EQ(hint("[*] --> Open", "in a state machine"), hint("Open --> Paid", "in a state machine"));
}

TEST_F(TestSyntaxHint, ARuleWrittenAsCodeIsShownAsARuleWritesIt) {
  EXPECT_EQ(hint("for all class c in shop@store", "in a rule"), "; a rule's range is written for class c in shop@store");
  EXPECT_EQ(hint("holds name(c) == \"Order\"", "in a rule"), "; compare with one =");
  EXPECT_EQ(hint("never m in c and m uses x", "in a rule"), "; the conditions of a rule are joined with commas: never m in c, m uses x");
  EXPECT_EQ(hint("for class c in shop.store", "in a rule"), "; a package and what it holds are joined with @ and ::, as shop@store::Cart");
}

TEST_F(TestSyntaxHint, AnErrorAtABraceNamesTheNextLineWhenItHoldsTheForm) {
  const std::string text = "package shop {\n  sequence Cart::add {\n    stock.has(item)\n  }\n}\n";
  EXPECT_EQ(SyntaxHint::of(text, 2, "in a module"), "; on line 3 a call is written self -> stock.has(item) -> ok");
  EXPECT_EQ(SyntaxHint::of(text, 1, "in a module"), "");  // the next line opens a block: no form of the table
}

TEST_F(TestSyntaxHint, ALineTheTableDoesNotKnowHasNoHint) {
  EXPECT_EQ(hint("class Cart { + x( }"), "");
  EXPECT_EQ(hint("title: The cart shall hold items"), "");
  EXPECT_EQ(SyntaxHint::of("package p {\n", 9, "in a module"), "");  // past the end of the file
}

// M39 (DS-877): an error at the brace that opens a block is placed on the first line inside it, named by the block
TEST_F(TestSyntaxHint, AnErrorAtTheBraceOfABlockIsPlacedOnTheFirstLineInsideIt) {
  const drift::ds::model::Metamodel metamodel;
  const std::string text = "package shop {\n  - module desk {\n    sequence Cart::add {\n\n      if ok {\n      }\n    }\n  }\n}\n";
  const auto in = SyntaxHint::insideTheBlock(text, 3, 24, metamodel);
  ASSERT_TRUE(in.has_value());
  EXPECT_EQ(in->line, 5);  // a blank line is skipped
  EXPECT_EQ(in->column, 7);
  EXPECT_EQ(in->written, "if ok {");
  EXPECT_EQ(in->place, "in a sequence");
  const auto module = SyntaxHint::insideTheBlock(text, 2, 17, metamodel);  // after its visibility mark
  ASSERT_TRUE(module.has_value());
  EXPECT_EQ(module->place, "in a module");
}

TEST_F(TestSyntaxHint, AnErrorElsewhereOrInABlockOfNoKindOrAnEmptyOneIsLeftWhereItIs) {
  const drift::ds::model::Metamodel metamodel;
  EXPECT_FALSE(SyntaxHint::insideTheBlock("  sequence Cart::add {\n    x\n  }\n", 1, 3, metamodel));  // not at the brace
  EXPECT_FALSE(SyntaxHint::insideTheBlock("  weather Cart {\n    x\n  }\n", 1, 16, metamodel));       // no kind named weather
  EXPECT_FALSE(SyntaxHint::insideTheBlock("  sequence Cart::add {\n\n  }\n", 1, 22, metamodel));      // nothing inside
  EXPECT_FALSE(SyntaxHint::insideTheBlock("  sequence Cart::add {", 1, 22, metamodel));               // the file ends
}

}  // namespace
