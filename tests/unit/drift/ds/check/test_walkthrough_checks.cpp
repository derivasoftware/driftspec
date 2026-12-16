// W-WALK-EMPTY, generated from the driftspec domain (DS-596, DS-1096): WalkthroughChecks::run over a workspace bound
// here, as WalkthroughCheck runs it, and what it needs to run.
#include <gtest/gtest.h>

#include <set>
#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Context.hpp"
#include "drift/ds/check/WalkthroughChecks.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// The messages WalkthroughChecks::run says, over a workspace written here.
std::set<std::string> said(const std::string& text) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  const auto file = parser.parseText("a.ds", text);
  EXPECT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
  binder.bind(file);
  const drift::ds::check::Context context(model, metamodel);
  std::vector<drift::core::finding::Finding> out;
  drift::ds::check::WalkthroughChecks::run(context, out);
  std::set<std::string> messages;
  for (const auto& f : out) messages.insert(f.message);
  return messages;
}

}  // namespace

TEST(TestWalkthroughChecks, AWalkthroughWithAStepHasOneAndOneWithNoneIsSaid) {
  // the binder relates a walkthrough to its steps as contains, never as steps (DS-1096)
  const auto messages = said(
      "diagram MAP {\n  kind: class\n}\n"
      "diagram WALK_full {\n  kind: walkthrough\n  step One {\n    show: MAP\n    text: A sentence.\n  }\n}\n"
      "diagram WALK_none {\n  kind: walkthrough\n}\n");
  EXPECT_EQ(messages, (std::set<std::string>{"diagram:WALK_none has no step: write step <title> { ... }"}));
}

TEST(TestWalkthroughChecks, AStepThatSaysNothingIsSaidByItsLabelAndOneWithNoShowIsAMapStep) {
  // a step with no show: plays on the global map: nothing is said of it (DS-1162, REQ-00242-2)
  const auto messages = said(
      "diagram MAP {\n  kind: class\n}\n"
      "diagram WALK {\n  kind: walkthrough\n  step Silent {\n    show: MAP\n  }\n  step OnTheMap {\n    text: A sentence.\n  }\n}\n");
  EXPECT_EQ(messages, (std::set<std::string>{"diagram:WALK::1 (Silent) says nothing: write text: <a sentence>"}));
}

TEST(TestWalkthroughChecks, ItNeedsTheLinkerThatRelatesWhatAScopeHolds) {
  EXPECT_EQ(drift::ds::check::WalkthroughChecks::needs(), (std::vector<std::string>{"linker"}));
}
