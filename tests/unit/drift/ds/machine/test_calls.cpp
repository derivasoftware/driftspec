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
#include "drift/ds/machine/Senders.hpp"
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

const char* const kSenders =
    "    class Clock {\n"
    "      + tick() -> none\n"
    "    }\n"
    "    class Desk {\n"
    "      - owns order: Order\n"
    "      - owns clock: Clock\n"
    "      + run() -> none\n"
    "      + wait() -> none\n"
    "      + idle() -> none\n"
    "    }\n"
    "    sequence Desk::run {\n"
    "      self -> clock.tick()\n"
    "      opt paid / paid {\n"
    "        self -> order.pay()\n"
    "      }\n"
    "      self -> order.ship()\n"
    "      opt again / twice {\n"
    "        self -> order.ship()\n"
    "      }\n"
    "    }\n"
    "    sequence Desk::wait {\n"
    "      self -> clock.tick()\n"
    "    }\n"
    "    sequence Order::ship {\n"
    "      self -> self.pay()\n"
    "    }\n";

/// Only the behaviours that send a message to a subject are walked for its machine (DS-925): one to a member
/// named by its type, one to self by the behaviour's holder, wherever in the behaviour it is written.
TEST_F(TestCallsWalk, TheBehavioursThatSendToASubjectAreThoseThatMessageIt) {
  load(std::string(kOrder) + kSenders);
  const drift::ds::machine::Senders senders(model);
  std::vector<std::string> order;
  for (const auto* sequence : senders.of("p@m::Order")) order.push_back(sequence->id);
  EXPECT_EQ(order, (std::vector<std::string>{"p@m::Desk::run::sequence", "p@m::Order::ship::sequence"}));
  std::vector<std::string> clock;
  for (const auto* sequence : senders.of("p@m::Clock")) clock.push_back(sequence->id);
  EXPECT_EQ(clock, (std::vector<std::string>{"p@m::Desk::run::sequence", "p@m::Desk::wait::sequence"}));
  EXPECT_TRUE(senders.of("p@m::Desk").empty());  // Desk::idle is written nowhere, and nothing messages a Desk
}

/// One walk over the senders says what the two walks over every behaviour say, in the same order (DS-925).
TEST_F(TestCallsWalk, OneWalkOverTheSendersSaysWhatBothWalksOverEveryBehaviourSay) {
  load(std::string(kOrder) + kSenders);
  const drift::ds::machine::Machine machine(model, *model.find("p@m::Order::state"));
  const drift::ds::machine::Walked walked = machine.walked(drift::ds::machine::Senders(model));
  const auto same = [](const std::vector<drift::ds::machine::Call>& a, const std::vector<drift::ds::machine::Call>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
      if (a[i].behaviour != b[i].behaviour || a[i].message != b[i].message || a[i].from != b[i].from || a[i].fits != b[i].fits)
        return false;
    return true;
  };
  EXPECT_EQ(machine.calls().size(), 4u);  // pay, ship, ship of Desk::run; pay of Order::ship; none of Clock
  EXPECT_TRUE(same(walked.calls, machine.calls()));
  EXPECT_FALSE(machine.misfitsOnNamedPaths().empty());
  EXPECT_TRUE(same(walked.misfitsOnNamedPaths, machine.misfitsOnNamedPaths()));
}

/// Every state diagram drawn reads the model's one list of senders (DS-938): made at the first question, kept by
/// the model, and made again after the model changes.
TEST_F(TestCallsWalk, OneModelHasOneSendersKeptUntilItChanges) {
  load(std::string(kOrder) + kSenders);
  const drift::ds::machine::Senders& first = drift::ds::machine::Senders::over(model);
  EXPECT_EQ(&drift::ds::machine::Senders::over(model), &first);
  EXPECT_EQ(first.of("p@m::Order").size(), 2u);
  EXPECT_NE(model.derived("machine::Senders"), nullptr);
  model.annotate("p@m::Order", "note", "changed");
  EXPECT_EQ(model.derived("machine::Senders"), nullptr);
  EXPECT_EQ(drift::ds::machine::Senders::over(model).of("p@m::Order").size(), 2u);
}

}  // namespace
