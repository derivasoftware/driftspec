#include <gtest/gtest.h>

#include <memory>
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

/// What a calls diagram takes (DS-674), over inih.
class TestCallsFilter : public ::testing::Test {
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

TEST_F(TestCallsFilter, ItsCallersAreTheFunctionsThePatternsTake) {
  const drift::ds::query::CallsFilter filter({"inih@ini::ini_parse"});
  const auto callers = filter.callers(model);
  ASSERT_EQ(callers.size(), 1u);
  EXPECT_EQ(*callers.begin(), "inih@ini::ini_parse");
}

TEST_F(TestCallsFilter, ItsBoxesAddWhatTheyCallAndItsSelectionTheModuleAround) {
  const drift::ds::query::CallsFilter filter({"inih@ini::ini_parse_stream"});
  const auto boxes = filter.boxes(model);
  EXPECT_TRUE(boxes.count("inih@ini::ini_lskip"));
  EXPECT_TRUE(boxes.count("inih@ini::ini_handler"));  // the contract a parameter's call reaches
  EXPECT_FALSE(boxes.count("inih@ini::ini_parse"));   // a caller of it is not what it calls
  EXPECT_TRUE(filter.select(model).count("inih@ini"));
}

TEST_F(TestCallsFilter, ADiagramOfKindCallsGetsIt) {
  const auto filter = drift::ds::query::FilterFactory::of(metamodel, *model.find("diagram:CALLS_ini"));
  EXPECT_NE(dynamic_cast<const drift::ds::query::CallsFilter*>(filter.get()), nullptr);
}

}  // namespace
