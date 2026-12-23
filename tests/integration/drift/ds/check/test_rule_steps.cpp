#include <gtest/gtest.h>

#include <cstddef>
#include <string>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Evaluator.hpp"
#include "drift/ds/check/Resolver.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

// steps deciding the rules may take per entity of the model (CST-00719-1): 228 were counted (DS-783)
constexpr std::size_t kPerEntity = 250;

/// Deciding the rules of DriftSpec's own design takes a bounded number of steps: a count, the same on every machine.
// @verifies VER-00719-1
TEST(TestRuleSteps, DecidingTheRulesOfDriftspecsDesignTakesAtMostItsBudgetOfSteps) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_SOURCE_DIR) + "/design")) binder.bind(f);
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());  // linked, and its rules decided once
  const drift::ds::check::Resolver resolver(model);
  const auto steps = [&] {
    drift::ds::check::Evaluator evaluator(model, metamodel, resolver);
    evaluator.run();
    return evaluator.steps();
  };
  const std::size_t taken = steps();
  EXPECT_EQ(steps(), taken);                  // a count: the same each time
  EXPECT_GT(taken, model.entities().size());  // the rules were decided
  EXPECT_LE(taken, kPerEntity * model.entities().size()) << taken << " steps for " << model.entities().size() << " entities";
  RecordProperty("steps", std::to_string(taken));
  RecordProperty("entities", std::to_string(model.entities().size()));
}

}  // namespace
