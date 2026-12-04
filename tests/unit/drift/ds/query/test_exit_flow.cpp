#include <gtest/gtest.h>

#include <set>
#include <string>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/query/Calls.hpp"
#include "drift/ds/query/ExitFlow.hpp"

namespace {

/// How each function of the calltree corpus can end (DS-835): what starts in it, and what its calls let up.
class TestExitFlow : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/calltree")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  // each exit as "<failure or value> from <where it starts>"
  static std::set<std::string> said(const drift::ds::query::ExitFlow& flow, const std::string& function) {
    std::set<std::string> out;
    for (const auto& e : flow.of("walk@tree::" + function)) out.insert((e.fails.empty() ? e.value : e.fails) + " from " + e.from);
    return out;
  }
};

TEST_F(TestExitFlow, WhatStartsInAFunctionIsItsOwn) {
  const drift::ds::query::Calls calls(model);
  drift::ds::query::ExitFlow flow(calls);
  flow.follow("walk@tree::load");
  EXPECT_EQ(said(flow, "load"), (std::set<std::string>{"Unreadable from ", "2 from "}));
}

TEST_F(TestExitFlow, AFailurePassesUpUntilAnAttemptHandlesIt) {
  const drift::ds::query::Calls calls(model);
  drift::ds::query::ExitFlow flow(calls);
  flow.follow("walk@tree::main");
  EXPECT_TRUE(said(flow, "visit").count("Unreadable from load"));  // the walk calls itself and lets it up
  EXPECT_TRUE(said(flow, "scan").count("Unreadable from load"));
  EXPECT_TRUE(said(flow, "scan").count("2 from load"));             // scan returns what load gave it
  EXPECT_EQ(said(flow, "main").count("Unreadable from load"), 1u);  // main's attempt handles the visit's, not the scan's
}

TEST_F(TestExitFlow, AFunctionNotFollowedHasNoExitsAndNothingIsCountedTwice) {
  const drift::ds::query::Calls calls(model);
  drift::ds::query::ExitFlow flow(calls);
  EXPECT_TRUE(flow.of("walk@tree::main").empty());
  flow.follow("walk@tree::scan");
  const std::size_t steps = flow.steps();
  EXPECT_GT(steps, 0u);
  flow.follow("walk@tree::scan");  // followed once
  EXPECT_EQ(flow.steps(), steps);
}

}  // namespace
