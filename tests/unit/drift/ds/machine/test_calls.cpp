#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/machine/Calls.hpp"
#include "drift/ds/machine/Jump.hpp"
#include "drift/ds/machine/Machine.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// One walk of the behaviours written, for the calls of one machine's events (DS-250).
class TestCallsWalk : public ::testing::Test {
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

TEST_F(TestCallsWalk, ACallOfAnEventIsFoundWithTheStatesItsReceiverMayBeIn) {
  load(std::string(kOrder) +
       "    class Desk {\n"
       "      - owns order: Order\n"
       "      + run() -> none\n"
       "    }\n"
       "    sequence Desk::run {\n"
       "      self -> order.ship()\n"
       "    }\n");
  const drift::ds::model::Entity& machine = *model.find("p@m::Order::state");
  const std::vector<drift::ds::machine::Jump> jumps = drift::ds::machine::Jump::of(machine);
  const std::vector<std::string> states = drift::ds::machine::Machine(model, machine).states();
  const std::string subject = "p@m::Order";
  const drift::ds::machine::Calls walk(model, subject, jumps, states);
  std::vector<drift::ds::machine::Call> found;
  walk.of(*model.find("p@m::Desk::run::sequence"), found);
  ASSERT_EQ(found.size(), 1u);
  EXPECT_EQ(found[0].behaviour, "Desk::run");
  EXPECT_EQ(found[0].event, "ship");
  EXPECT_EQ(found[0].from, (std::vector<std::string>{"Open", "Paid", "Shipped"}));  // the first call: any state
  EXPECT_TRUE(found[0].fits);
}

TEST_F(TestCallsWalk, ACallThatDoesNotFitOnANamedPathIsFoundWithItsScenario) {
  load(std::string(kOrder) +
       "    class Desk {\n"
       "      - owns order: Order\n"
       "      + run() -> none\n"
       "    }\n"
       "    sequence Desk::run {\n"
       "      self -> order.ship()\n"
       "      opt again / twice {\n"
       "        self -> order.ship()\n"
       "      }\n"
       "    }\n");
  const drift::ds::model::Entity& machine = *model.find("p@m::Order::state");
  const std::vector<drift::ds::machine::Jump> jumps = drift::ds::machine::Jump::of(machine);
  const std::vector<std::string> states = drift::ds::machine::Machine(model, machine).states();
  const std::string subject = "p@m::Order";
  std::vector<drift::ds::machine::Call> found;
  drift::ds::machine::Calls(model, subject, jumps, states).onNamedPaths(*model.find("p@m::Desk::run::sequence"), found);
  ASSERT_EQ(found.size(), 1u);
  EXPECT_EQ(found[0].behaviour, "Desk::run / twice");
  EXPECT_EQ(found[0].from, std::vector<std::string>{"Shipped"});
  const auto misfits = drift::ds::machine::Machine(model, machine).misfitsOnNamedPaths();
  ASSERT_EQ(misfits.size(), 1u);
  EXPECT_EQ(misfits[0].message, found[0].message);
}

}  // namespace
