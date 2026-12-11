// W-DEFINITION-NO-CASE and W-RULE-NO-CLAIM, generated from the driftspec domain (DS-596, DS-1087, DS-1088): RuleChecks::run over a
// workspace bound here, as RuleCheck runs it, and what it needs to run.
#include <gtest/gtest.h>

#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Context.hpp"
#include "drift/ds/check/RuleChecks.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// What RuleChecks::run finds over a workspace written here, each finding as (code, subject).
std::set<std::pair<std::string, std::string>> found(const std::string& text) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  const auto file = parser.parseText("a.ds", text);
  EXPECT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
  binder.bind(file);
  const drift::ds::check::Context context(model, metamodel);
  std::vector<drift::core::finding::Finding> out;
  drift::ds::check::RuleChecks::run(context, out);
  std::set<std::pair<std::string, std::string>> codes;
  for (const auto& f : out) codes.insert({f.code, f.subject});
  return codes;
}

}  // namespace

TEST(TestRuleChecks, ADefinitionThatSaysNoCaseIsFoundAndOneWithACaseIsNot) {
  const auto codes = found(
      "package p {\n"
      "  definition no-case(x) {\n"
      "    title: says no case\n"
      "  }\n"
      "  definition one-case(x) {\n"
      "    title: says one case\n"
      "    if x is class\n"
      "  }\n"
      "}\n");
  EXPECT_EQ(codes, (std::set<std::pair<std::string, std::string>>{{"W-DEFINITION-NO-CASE", "p@no-case"}}));
}

TEST(TestRuleChecks, ARuleSaysOneClaimAndOneWhoseTextHasASemicolonInQuotesIsOne) {
  const auto codes = found(
      "package p {\n"
      "  module m {\n"
      "    class Alpha {\n"
      "    }\n"
      "  }\n"
      "  rule none {\n"
      "    for class c in p@m\n"
      "  }\n"
      "  rule two {\n"
      "    for class c in p@m\n"
      "    holds name(c) matches \"^A\"\n"
      "    never name(c) matches \"^z\"\n"
      "  }\n"
      "  rule one {\n"
      "    for class c in p@m\n"
      "    holds name(c) matches \"^[^;]+$\"\n"
      "  }\n"
      "}\n");
  EXPECT_EQ(codes, (std::set<std::pair<std::string, std::string>>{{"W-RULE-NO-CLAIM", "p@none"}, {"W-RULE-NO-CLAIM", "p@two"}}));
}

TEST(TestRuleChecks, ItReadsOnlyWhatTheBindersWriteSoItNeedsNoStep) {
  // the definitions' if and the rules' holds and never are written by the binder: RuleCheck, its host, may run it before any other step
  // (DS-1087)
  EXPECT_TRUE(drift::ds::check::RuleChecks::needs().empty());
}
