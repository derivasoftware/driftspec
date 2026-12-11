#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/delta/ModelDelta.hpp"
#include "drift/core/delta/Print.hpp"
#include "drift/core/facts/FactBase.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/api/Api.hpp"
#include "drift/ds/check/Selection.hpp"
#include "drift/ds/export/FactsExport.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

using drift::core::delta::FindingChange;
using drift::core::delta::ModelDelta;
using drift::core::delta::Print;
using drift::core::facts::FactBase;
using drift::ds::check::Selection;
using drift::ds::check::Step;

/// The small golden workspace checked with the steps given, its facts framed as the engine named.
Print printed(const drift::ds::model::Metamodel& metamodel, const Selection& steps, const std::string& engine) {
  const drift::ds::api::Api api(metamodel);
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  const auto files = parser.parseDirectory(std::string(DRIFTSPEC_SOURCE_DIR) + "/tests/system/python/golden/workspaces/small");
  const auto model = api.checked(api.bound(files), steps);
  FactBase facts;
  drift::ds::exporter::FactsExport(metamodel).fill(model, {"small"}, facts, engine);
  return Print(facts);
}

/// One design checked by two engines, the earlier without the check of diagrams: the finding only the later engine
/// reports appears with the engine as its cause and no key of the facts; the same design under one engine gives no
/// finding change (REQ-01482-1, DS-1040).
TEST(TestFindingCauses, AFindingOnlyAnotherEngineReportsIsPutDownToTheEngine) {
  const drift::ds::model::Metamodel metamodel;
  const std::vector<Step> steps{Step::Linker,   Step::Behaviour, Step::Derivation,    Step::Failures,  Step::Interfaces,
                                Step::UseCases, Step::Scenarios, Step::FailureChecks, Step::Structure, Step::Dependencies,
                                Step::Rules,    Step::Levels,    Step::States,        Step::Order,     Step::Walkthroughs};
  const Print earlier = printed(metamodel, Selection::of(steps), "0.0.1");
  const Print later = printed(metamodel, Selection::every(), metamodel.version());
  const ModelDelta delta = Print::diff(earlier, later);
  ASSERT_EQ(delta.findingsAdded.size(), 1u);
  EXPECT_EQ(delta.findingsAdded[0].code, "W-DIAGRAM-UNDECLARED");
  EXPECT_EQ(delta.findingsAdded[0].cause, "engine");
  EXPECT_TRUE(delta.findingsAdded[0].keys.empty());
  EXPECT_TRUE(delta.findingsRemoved.empty());
  EXPECT_TRUE(delta.findingsChanged.empty());

  const ModelDelta same = Print::diff(later, printed(metamodel, Selection::every(), metamodel.version()));
  EXPECT_TRUE(same.findingsAdded.empty() && same.findingsRemoved.empty() && same.findingsChanged.empty());
}

}  // namespace
