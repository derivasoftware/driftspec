// @verifies VER-01482-1
#include <gtest/gtest.h>

#include <algorithm>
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

/// What a delta's findings are, to say on a failure: added, removed and changed, each code, subject and cause.
std::string listed(const ModelDelta& delta) {
  std::string out;
  const auto add = [&out](const char* what, const std::vector<FindingChange>& fs) {
    for (const auto& f : fs) out += std::string(what) + " " + f.code + " " + f.subject + " " + f.cause + "\n";
  };
  add("added", delta.findingsAdded);
  add("removed", delta.findingsRemoved);
  add("changed", delta.findingsChanged);
  return out;
}

/// One design written as text, checked by every step, its facts framed under this engine.
Print printedText(const drift::ds::model::Metamodel& metamodel, const std::string& text) {
  const drift::ds::api::Api api(metamodel);
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  const auto model = api.checked(api.bound({parser.parseText("p.ds", text)}), Selection::every());
  FactBase facts;
  drift::ds::exporter::FactsExport(metamodel).fill(model, {"p"}, facts, metamodel.version());
  return Print(facts);
}

/// Two classes named Workspace in two modules of one package, and a bare Workspace written in a third: the finding
/// reads both. `native` names the first module's.
std::string twoWorkspaces(const std::string& native) {
  return "package p {\n"
         "  module " +
         native +
         " {\n    class Workspace {\n      + open() -> int\n    }\n  }\n"
         "  module lsp {\n    class Workspace {\n      + open() -> int\n    }\n  }\n"
         "  module live {\n    class Live {\n      - workspace: Workspace\n      + reload() -> int\n    }\n  }\n"
         "}\n";
}

/// The W-NAME-AMBIGUOUS of a delta that went and came, as a reload compares them, by key: each must have a cause the
/// facts give, and the one gone must name `key` among the keys of the fact delta it binds.
void bothExplained(const ModelDelta& delta, const std::string& key) {
  const auto ambiguous = [](const std::vector<FindingChange>& fs) {
    const FindingChange* found = nullptr;
    for (const auto& f : fs)
      if (f.code == "W-NAME-AMBIGUOUS") found = &f;
    return found;
  };
  const FindingChange* gone = ambiguous(delta.findingsRemoved);
  const FindingChange* come = ambiguous(delta.findingsAdded);
  ASSERT_NE(gone, nullptr) << listed(delta);
  ASSERT_NE(come, nullptr) << listed(delta);
  EXPECT_EQ(gone->cause, "facts");
  EXPECT_EQ(come->cause, "facts");
  EXPECT_NE(std::find(gone->keys.begin(), gone->keys.end(), key), gone->keys.end()) << listed(delta);
}

/// A finding that names two candidates is bound to them, so renaming the module of one, compared as a reload compares,
/// puts its going and its coming down to the facts, the candidate's keys, not "unexplained" (DS-1068: the three
/// unexplained of DS-1040's history at MR 235, native renamed _native; REQ-01482-1).
TEST(TestFindingCauses, AnAmbiguousNameChangesForTheCandidateItReads) {
  const drift::ds::model::Metamodel metamodel;
  bothExplained(Print::diff(printedText(metamodel, twoWorkspaces("native")), printedText(metamodel, twoWorkspaces("_native"))),
                "p@native::Workspace");
}

/// A call two overloads take names both: changing the parameter type of one puts the finding's going and coming
/// down to the overload's keys, though the sequence it is about is untouched (DS-1068, REQ-01482-1).
TEST(TestFindingCauses, AnAmbiguousCallChangesForTheOverloadItReads) {
  const drift::ds::model::Metamodel metamodel;
  const auto till = [](const std::string& type) {
    return "package p {\n  module m {\n    class Till {\n      + add(x: int) -> int\n      + add(x: " + type +
           ") -> int\n      + pay() -> int\n    }\n    sequence Till::pay {\n      -> add(1)\n    }\n  }\n}\n";
  };
  bothExplained(Print::diff(printedText(metamodel, till("str")), printedText(metamodel, till("text"))), "p@m::Till::add(str)");
}

}  // namespace
