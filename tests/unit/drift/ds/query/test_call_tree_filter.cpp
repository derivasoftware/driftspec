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

/// What a call tree takes (DS-675), over inih.
class TestCallTreeFilter : public ::testing::Test {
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

TEST_F(TestCallTreeFilter, ItsRootsAreWhatThePatternsTake) {
  const drift::ds::query::CallTreeFilter filter({"inih@ini::ini_parse"}, 1);
  ASSERT_EQ(filter.roots(model).size(), 1u);
  EXPECT_EQ(filter.roots(model)[0], "inih@ini::ini_parse");
  EXPECT_EQ(filter.levels(), 1);
}

TEST_F(TestCallTreeFilter, ItSelectsWhatTheTreeReachesAsDeepAsAsked) {
  const auto one = drift::ds::query::CallTreeFilter({"inih@ini::ini_parse"}, 1).select(model);
  EXPECT_TRUE(one.count("inih@ini::ini_parse_file"));
  EXPECT_FALSE(one.count("inih@ini::ini_parse_stream"));  // two levels down
  const auto every = drift::ds::query::CallTreeFilter({"inih@ini::ini_parse"}, 1000).select(model);
  EXPECT_TRUE(every.count("inih@ini::ini_strncpy0"));
}

TEST_F(TestCallTreeFilter, ADiagramOfKindCalltreeGetsItWithItsDepth) {
  const auto filter = drift::ds::query::FilterFactory::of(metamodel, *model.find("diagram:CALLTREE_parse"));
  const auto* tree = dynamic_cast<const drift::ds::query::CallTreeFilter*>(filter.get());
  ASSERT_NE(tree, nullptr);
  EXPECT_EQ(tree->levels(), 1000);  // depth: *
}

}  // namespace
