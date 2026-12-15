// W-FIELD-VALUE, generated from the driftspec domain's checks over every module's kinds (DS-1109; it was
// StructureCheck::checkFields): FieldValueChecks::run over a workspace bound and checked here, as StructureCheck runs
// it, and what it needs to run.
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Context.hpp"
#include "drift/ds/check/FieldValueChecks.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// The messages FieldValueChecks::run says over a workspace written here, after the steps of the check ran.
std::vector<std::string> said(const std::string& text) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  const auto file = parser.parseText("a.ds", text);
  EXPECT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
  binder.bind(file);
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  const drift::ds::check::Context context(model, metamodel);
  std::vector<drift::core::finding::Finding> out;
  drift::ds::check::FieldValueChecks::run(context, out);
  std::vector<std::string> messages;
  for (const auto& f : out) messages.push_back(f.message);
  return messages;
}

}  // namespace

TEST(TestFieldValueChecks, AValueAClosedFieldDoesNotTakeIsSaidWithTheValuesItTakes) {
  EXPECT_EQ(said("package p {\n  requirement REQ-00001-1 {\n    title: t\n    status: aproved\n  }\n}\n"),
            (std::vector<std::string>{"requirement REQ-00001-1 has status: aproved, which is none of draft, approved, obsolete"}));
}

TEST(TestFieldValueChecks, EachValueOfAListIsSaidAsWrittenAnEntitysFieldsByName) {
  // hide before kind before show; colours written twice said twice, as checkFields said it (DS-1163 would say it once)
  EXPECT_EQ(said("diagram CL_P {\n  kind: clas\n  show: colours, notes, colours\n  hide: bodies\n}\n"),
            (std::vector<std::string>{
                "diagram CL_P has hide: bodies, which is none of fields, methods",
                "diagram CL_P has kind: clas, which is none of class, sequence, state, table, requirement, interface, tour, "
                "walkthrough, calls, calltree, callers, deployment",
                "diagram CL_P has show: colours, which is none of ownership, multiplicity, operators, notes, requirements, "
                "derived-stereotypes, design, verifications, stacks, rules",
                "diagram CL_P has show: colours, which is none of ownership, multiplicity, operators, notes, requirements, "
                "derived-stereotypes, design, verifications, stacks, rules"}));
}

TEST(TestFieldValueChecks, AValueItTakesAnEmptyFieldAndAnUnwrittenOneAreNoFinding) {
  EXPECT_TRUE(said("package p {\n  interface api {\n    kind: http\n  }\n  deployment app {\n    kind: executable\n  }\n"
                   "  verification VER-00001-1 {\n    title: t\n  }\n}\n")
                  .empty());
}

TEST(TestFieldValueChecks, ItNeedsNoStep) { EXPECT_TRUE(drift::ds::check::FieldValueChecks::needs().empty()); }
