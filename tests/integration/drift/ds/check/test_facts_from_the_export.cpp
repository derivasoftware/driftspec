// The facts a rule is evaluated over are driftcore's rules facts over the base FactsExport fills (DS-1201, DS-1210,
// REQ-01667-1): what the rules read comes from the fact base, by the words FactsExport lends.
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Facts.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

using Pairs = std::vector<std::pair<std::string, std::string>>;

/// A library deployment that captures a module it does not nest, and a sequence that calls an operation with two
/// arguments, one a string that holds commas and parentheses: read, checked, its rules not yet decided.
class TestFactsFromTheExport : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto core = parser.parseText("core.ds",
                                       "package core {\n  module memory {\n    class Region { }\n  }\n"
                                       "  deployment libcore {\n    kind: library\n    @contains core@memory\n"
                                       "    module text {\n      class Lines { }\n    }\n  }\n}\n");
    const auto shop = parser.parseText("shop.ds",
                                       "package shop {\n  module store {\n"
                                       "    class Cart {\n      + put(prices: dict[str, int], n: int) -> int\n"
                                       "      + total() -> int\n    }\n"
                                       "    sequence Cart::total {\n        -> put(\"f(g(a, b))\", 2)\n    }\n  }\n}\n");
    ASSERT_FALSE(core.hasSyntaxErrors) << core.errorDetail;
    ASSERT_FALSE(shop.hasSyntaxErrors) << shop.errorDetail;
    binder.bind(core);
    binder.bind(shop);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }
};

/// The rules read the facts from the base the export fills: a capture is one of contains' pairs and holds nothing in
/// the tree, and a call passes each argument written in its own field, paired with the parameter of what it calls.
// @verifies VER-01667-1
TEST_F(TestFactsFromTheExport, ACaptureIsContainsToARuleAndACallPassesEachArgumentAsWritten) {
  drift::ds::check::Facts facts(model, metamodel);
  facts.index();
  std::string deployment;
  for (const auto& pair : model.entities())
    if (pair.second.kind == drift::ds::model::Kind::Deployment) deployment = pair.first;
  ASSERT_FALSE(deployment.empty());
  std::vector<std::string> held;
  facts.eachTarget(facts.relationIndex("contains"), &deployment, [&held](const std::string* to) {
    held.push_back(*to);
    return true;
  });
  EXPECT_NE(std::find(held.begin(), held.end(), "core@memory"), held.end());  // the capture, as contains
  const std::string memory = "core@memory";
  ASSERT_NE(facts.parentOf(&memory), nullptr);
  EXPECT_EQ(*facts.parentOf(&memory), "core");  // the tree holds it where it is nested, not where captured
  const std::string put = "shop@store::Cart::put";
  std::string call;
  facts.eachSource(facts.relationIndex("calls"), &put, [&call](const std::string* from) {
    call = *from;
    return false;
  });
  ASSERT_FALSE(call.empty());
  EXPECT_EQ(facts.argsTo(call), (Pairs{{"prices", "\"f(g(a, b))\""}, {"n", "2"}}));
}

}  // namespace
