// E-MSG-ARITY, generated from the driftspec domain (DS-596): BehaviourChecks::run over a workspace bound and checked
// here, so each call is related, as BehaviourTyping runs it at its end, and what it needs to run.
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/BehaviourChecks.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Context.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// What BehaviourChecks::run says of the calls written here.
std::vector<std::string> said(const std::string& text) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(parser.parseText("a.ds", text));
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  const drift::ds::check::Context context(model, metamodel);
  std::vector<drift::core::finding::Finding> out;
  drift::ds::check::BehaviourChecks::run(context, out);
  std::vector<std::string> messages;
  for (const auto& f : out) messages.push_back(f.message);
  return messages;
}

}  // namespace

TEST(TestBehaviourChecks, ACallPassesExactlyItsParametersOrWithinTheRangeTheirDefaultsLeave) {
  EXPECT_EQ(said("package p {\n  module m {\n    function one(a: int) -> int\n"
                 "    function ranged(a: int, b: int = 1) -> int\n    function caller(x: int) -> int\n"
                 "    sequence caller {\n      -> one(x, x)\n      -> one(x)\n      -> ranged()\n      -> ranged(x)\n"
                 "      -> ranged(x, x)\n      -> ranged(x, x, x)\n    }\n  }\n}\n"),
            (std::vector<std::string>{"p@m::one takes 1 parameter, 2 given", "p@m::ranged takes 1 to 2 parameters, 0 given",
                                      "p@m::ranged takes 1 to 2 parameters, 3 given"}));
}

TEST(TestBehaviourChecks, ItNeedsTheBehaviourThatRelatesEachCall) {
  EXPECT_EQ(drift::ds::check::BehaviourChecks::needs(), (std::vector<std::string>{"behaviour", "linker"}));
}
