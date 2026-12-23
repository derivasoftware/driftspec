// The checks generated from the driftspec domain run inside a step of ds's check, their host (DS-596). Each generated
// class says, in needs(), the steps that make what its checks read (driftdomain's REQ-01435-1): those must be the host
// itself or steps the host brings, so a selection of steps that runs the host runs what they read, and no selection
// changes what the generated checks find.
// @verifies VER-01436-1
#include <gtest/gtest.h>

#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/ArtefactChecks.hpp"
#include "drift/ds/check/BehaviourChecks.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Context.hpp"
#include "drift/ds/check/DiagramChecks.hpp"
#include "drift/ds/check/FieldChecks.hpp"
#include "drift/ds/check/FieldValueChecks.hpp"
#include "drift/ds/check/LanguageChecks.hpp"
#include "drift/ds/check/RuleChecks.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/check/StructureChecks.hpp"
#include "drift/ds/check/UseCaseChecks.hpp"
#include "drift/ds/check/WalkthroughChecks.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// Each generated class, by the step that runs it, with what it needs; a step may run several.
const std::vector<std::pair<std::string, std::vector<std::string>>>& hosted() {
  static const std::vector<std::pair<std::string, std::vector<std::string>>> out{
      {"structure", drift::ds::check::ArtefactChecks::needs()},        // StructureCheck::checkArtefacts (DS-965)
      {"structure", drift::ds::check::StructureChecks::needs()},       // StructureCheck::check (DS-596)
      {"structure", drift::ds::check::FieldChecks::needs()},           // StructureCheck::check (DS-1106)
      {"structure", drift::ds::check::FieldValueChecks::needs()},      // StructureCheck::check, after FieldChecks (DS-1109)
      {"usecases", drift::ds::check::UseCaseChecks::needs()},          // UseCaseContracts::checkUseCases (DS-596)
      {"derivation", drift::ds::check::LanguageChecks::needs()},       // Derivation::run, before fillLanguages (DS-596)
      {"behaviour", drift::ds::check::BehaviourChecks::needs()},       // BehaviourTyping::run, at its end (DS-596)
      {"rules", drift::ds::check::RuleChecks::needs()},                // RuleCheck::checkRules (DS-1087)
      {"diagrams", drift::ds::check::DiagramChecks::needs()},          // DiagramCheck::check (DS-596)
      {"walkthroughs", drift::ds::check::WalkthroughChecks::needs()},  // WalkthroughCheck::check (DS-596)
  };
  return out;
}

/// What a class run by `host` needs that the host does not bring: the host and every step it needs, at any depth.
std::set<std::string> missing(const std::map<std::string, std::unique_ptr<drift::ds::check::IStep>>& steps, const std::string& host,
                              const std::vector<std::string>& needs) {
  std::set<std::string> brought{host};
  std::vector<std::string> todo{host};
  while (!todo.empty()) {
    const std::string step = todo.back();
    todo.pop_back();
    for (const auto& need : steps.at(step)->needs())
      if (brought.insert(need).second) todo.push_back(need);
  }
  std::set<std::string> out;
  for (const auto& need : needs)
    if (!brought.count(need)) out.insert(need);
  return out;
}

class TestGeneratedHosts : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::ds::check::Context context{model, metamodel};
  const std::map<std::string, std::unique_ptr<drift::ds::check::IStep>> steps = drift::ds::check::StepFactory::of(context);
};

}  // namespace

TEST_F(TestGeneratedHosts, EachGeneratedClassNeedsOnlyItsHostAndTheStepsItsHostBrings) {
  for (const auto& [host, needs] : hosted()) {
    ASSERT_TRUE(steps.count(host)) << host << " is no step of ds's check";
    EXPECT_TRUE(missing(steps, host, needs).empty()) << "a class run by " << host << " needs a step it does not bring";
  }
}

TEST_F(TestGeneratedHosts, ANeedTheHostDoesNotBringIsSaidAndOneItBringsAtAnyDepthIsNot) {
  // the linker brings itself alone; rules bring behaviour, and the linker through it as well
  EXPECT_EQ(missing(steps, "linker", {"behaviour", "linker"}), std::set<std::string>{"behaviour"});
  EXPECT_TRUE(missing(steps, "rules", {"behaviour", "derivation", "linker", "rules"}).empty());
}

TEST_F(TestGeneratedHosts, EveryFieldAStepWritesIsOneItsKindDeclares) {
  // DS-1106: a check over the fields no kind declares (W-FIELD-UNKNOWN) needs no step because every field a step of the
  // check writes after binding is one its kind declares: derived (Model::annotate), one a user may write too (language,
  // filled down by Derivation), or one of an entity a step declares (a use case's scenario). Held here over every
  // workspace of the corpus, so needs() {} holds
  namespace ds = drift::ds;
  std::size_t written = 0;
  for (const auto& dir : std::filesystem::directory_iterator(DRIFTSPEC_CORPUS_DIR)) {
    if (!dir.is_directory()) continue;
    const ds::model::Metamodel meta;
    ds::model::Model bound{meta};
    drift::core::parse::Parser parser{ds::parse::DriftSpecLanguage::language()};
    ds::bind::Binder binder(bound, meta);
    for (const auto& f : parser.parseDirectory(dir.path().string())) binder.bind(f);
    std::map<std::string, std::map<std::string, std::string>> before;
    for (const auto& [id, e] : bound.entities()) before[id] = e.fields;
    ds::check::CheckerFactory::make(bound, meta)->run(binder.notes());
    const std::map<std::string, std::string> none;
    for (const auto& [id, e] : bound.entities()) {
      const auto held = before.find(id);
      const auto& had = held != before.end() ? held->second : none;
      for (const auto& [key, value] : e.fields) {
        const auto was = had.find(key);
        if (was != had.end() && was->second == value) continue;
        ++written;
        EXPECT_NE(meta.fieldOf(e.kind, key), nullptr)
            << dir.path().filename().string() << ": a step writes " << key << " on " << id << ", which its kind does not declare";
      }
    }
  }
  EXPECT_GT(written, 0U);  // the steps wrote fields: the corpus held the guard to something
}
