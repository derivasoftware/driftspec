// @verifies VER-00786-1
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/query/Query.hpp"

namespace {

using drift::ds::query::Answer;

/// The names that link nothing and look like one declared (DS-831, VER-00786-1).
class TestLooseNames : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  std::vector<Answer> namesOf(const std::string& source) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    binder.bind(parser.parseText("a.ds", source));
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    return drift::ds::query::Query(model, metamodel).ask("names", "");
  }

  /// A package shop with a class Stock, and a class Cart with these members.
  static std::string shop(const std::string& members) {
    return "package shop {\n  module store {\n    class Stock {\n      + has(item: string) -> bool\n    }\n    class Cart {\n" + members +
           "\n    }\n  }\n}\n";
  }
};

TEST_F(TestLooseNames, AMisspeltTypeIsListedWithTheOneItLooksLike) {
  const auto answers = namesOf(shop("      - stock: Stokc"));
  ASSERT_EQ(answers.size(), 1u);
  EXPECT_EQ(answers[0].kind, "name");
  EXPECT_EQ(answers[0].id, "shop@store::Cart::stock");
  EXPECT_EQ(answers[0].detail, "Stokc links nothing: did you mean shop@store::Stock");
}

TEST_F(TestLooseNames, APathWithAnotherSeparatorIsListed) {
  const auto answers = namesOf(shop("      - spare: shop::store::Stock"));
  ASSERT_EQ(answers.size(), 1u);
  EXPECT_EQ(answers[0].detail, "shop::store::Stock links nothing: did you mean shop@store::Stock");
}

TEST_F(TestLooseNames, AMisspeltReceiverIsListedWithTheAttribute) {
  const auto answers = namesOf(
      "package shop {\n  module store {\n    class Stock {\n      + has(item: string) -> bool\n    }\n    class Cart {\n"
      "      - stock: Stock\n      + add(item: string) -> bool\n    }\n    sequence Cart::add {\n"
      "      self -> stokc.has(item) -> ok\n      return ok\n    }\n  }\n}\n");
  ASSERT_EQ(answers.size(), 1u);
  EXPECT_EQ(answers[0].id, "shop@store::Cart::add::sequence");
  EXPECT_EQ(answers[0].detail, "stokc links nothing: did you mean shop@store::Cart::stock");
}

TEST_F(TestLooseNames, NamesOfTheCodeAndTemplateParametersAreNotListed) {
  EXPECT_TRUE(namesOf(shop("      - stock: Stock\n      - names: std::vector<std::string>\n      - socket: boost::Socket")).empty());
  // Stokc here is the class's own parameter, though it is one letter off Stock
  const auto own =
      namesOf("package box {\n  module m {\n    class Stock { }\n    class Holder<Stokc> {\n      - held: Stokc\n    }\n  }\n}\n");
  for (const auto& a : own) ADD_FAILURE() << a.id << " " << a.detail;
}

TEST_F(TestLooseNames, AShortNameOrOneWrittenOftenIsNoSlip) {
  // Stk is one letter off nothing; Bag is three letters, one off the class Bog: too short to call a slip
  EXPECT_TRUE(namesOf("package p {\n  module m {\n    class Bog { }\n    class C {\n      - b: Bag\n    }\n  }\n}\n").empty());
  // Stokc written four times is a name of the code, not a slip of the hand; written three times it is listed
  const std::string four = shop("      - a: Stokc\n      - b: Stokc\n      - c: Stokc\n      - d: Stokc");
  EXPECT_TRUE(namesOf(four).empty());
}

TEST_F(TestLooseNames, AThirdUseOfASlipIsStillListed) {
  EXPECT_EQ(namesOf(shop("      - a: Stokc\n      - b: Stokc\n      - c: Stokc")).size(), 3u);
}

TEST_F(TestLooseNames, AReceiverTheSequenceMakesIsNoSlip) {
  const auto answers = namesOf(
      "package shop {\n  module store {\n    class Stock {\n      + has(item: string) -> bool\n    }\n    class Cart {\n"
      "      - stock: Stock\n      + add(item: string) -> bool\n      + make() -> Box\n    }\n    sequence Cart::add {\n"
      "      local stokc: Box\n      -> make() -> stocks\n      self -> stocks.has(item) -> ok\n      self -> stokc.has(item) -> ok\n"
      "      return ok\n    }\n  }\n}\n");
  for (const auto& a : answers) ADD_FAILURE() << a.id << " " << a.detail;
}

TEST_F(TestLooseNames, TheyAreNoFindings) {
  EXPECT_FALSE(namesOf(shop("      - stock: Stokc")).empty());
  for (const auto& f : drift::ds::query::Query(model, metamodel).ask("findings", ""))
    EXPECT_EQ(f.detail.find("Stokc"), std::string::npos) << f.detail;
}

}  // namespace
