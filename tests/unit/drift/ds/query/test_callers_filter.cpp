#include <gtest/gtest.h>

#include <string>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/query/Filter.hpp"

namespace {

/// What a callers diagram takes (DS-677), over inih.
class TestCallersFilter : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/inih")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }
};

TEST_F(TestCallersFilter, ItsTargetsAreWhatThePatternsTakeAContractsOperationToo) {
  EXPECT_EQ(drift::ds::query::CallersFilter({"inih@ini::ini_strncpy0"}).targets(model).size(), 1u);
  EXPECT_EQ(drift::ds::query::CallersFilter({"inih@ini::ini_handler::call"}).targets(model).size(), 1u);
}

TEST_F(TestCallersFilter, ItSelectsEveryFunctionThatReachesTheTarget) {
  const auto taken = drift::ds::query::CallersFilter({"inih@ini::ini_strncpy0"}).select(model);
  EXPECT_EQ(taken.size(), 6u);
  EXPECT_TRUE(taken.count("inih@ini::ini_parse_string"));
  EXPECT_FALSE(taken.count("inih@ini::ini_lskip"));  // called by the same caller, but it does not reach the target
}

TEST_F(TestCallersFilter, ADiagramOfKindCallersGetsIt) {
  const auto filter = drift::ds::query::FilterFactory::of(metamodel, *model.find("diagram:CALLERS_strncpy0"));
  EXPECT_NE(dynamic_cast<const drift::ds::query::CallersFilter*>(filter.get()), nullptr);
}

}  // namespace
