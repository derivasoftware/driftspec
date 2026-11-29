#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/machine/Context.hpp"
#include "drift/ds/machine/StateRule.hpp"
#include "drift/ds/machine/Subject.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// What each name of a context may be worth, as the rules of a machine ask it (DS-249).
class TestContext : public ::testing::Test {
 protected:
  /// The model of a module `m` of a package `p` that holds the text given.
  void load(const std::string& body) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    binder.bind(parser.parseText("a.ds", "package p {\n  module m {\n" + body + "  }\n}\n"));
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
};

const char* const kOrder =
    "    enum Status { Open, Paid, Shipped }\n"
    "    class Order {\n"
    "      - status: Status = Open\n"
    "      - cancelled: bool = false\n"
    "      + pay() -> none\n"
    "      + ship() -> none\n"
    "    }\n"
    "    state Order {\n"
    "      Open if status = Open\n"
    "      Paid if status = Paid\n"
    "      Open -> Paid on pay [enough]\n"
    "      Paid -> Shipped on ship\n"
    "    }\n";

TEST_F(TestContext, TwoRulesThatAskDifferentValuesCannotHoldTogether) {
  load(kOrder);
  const drift::ds::machine::Subject order(model, "p@m::Order");
  const std::vector<drift::ds::machine::StateRule> rules = drift::ds::machine::StateRule::of(*model.find("p@m::Order::state"));
  ASSERT_EQ(rules.size(), 2u);
  drift::ds::machine::Context open, paid, both;
  EXPECT_TRUE(drift::ds::machine::Context::allowed(order, rules[0], &open));
  EXPECT_TRUE(drift::ds::machine::Context::allowed(order, rules[1], &paid));
  EXPECT_EQ(open.told(), "status = Open");
  EXPECT_FALSE(open.together(paid, &both));
  EXPECT_TRUE(open.together(open, &both));
}

TEST_F(TestContext, ContextsKnownInFullAreWithinARuleWhenEveryNameIsOneItAllows) {
  load(kOrder);
  const drift::ds::machine::Subject order(model, "p@m::Order");
  const std::vector<drift::ds::machine::StateRule> rules = drift::ds::machine::StateRule::of(*model.find("p@m::Order::state"));
  drift::ds::machine::Context open;
  ASSERT_TRUE(drift::ds::machine::Context::allowed(order, rules[0], &open));
  drift::ds::machine::Context defaults;
  defaults.set("status", {"Open"});
  EXPECT_TRUE(defaults.within(open));
  defaults.set("status", {"Paid"});
  EXPECT_FALSE(defaults.within(open));
}

}  // namespace
