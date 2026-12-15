#include <gtest/gtest.h>

#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/ds/check/DsChecks.hpp"
#include "drift/ds/check/DsDomain.hpp"
#include "drift/ds/check/DsNames.hpp"
#include "drift/ds/check/DsPlaces.hpp"
#include "drift/ds/check/Facts.hpp"
#include "drift/ds/check/Resolver.hpp"
#include "drift/ds/check/RuleValidator.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

using drift::core::rules::LiteralForm;
using drift::ds::model::Kind;

/// A formula checked before it is evaluated (DS-380): what it names, what it binds, what can never match.
class TestRuleValidator : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    declare(Kind::Package, "p", "");
    declare(Kind::Module, "p@m", "p");
    declare(Kind::Class, "p@m::A", "p@m");
    declare(Kind::Class, "p@m::B", "p@m");
    declare(Kind::Rule, "p@m::r", "p@m");
    declare(Kind::Definition, "p@m::d", "p@m");
    model.relate({"inherits", "p@m::A", "p@m::B", {}, ""});
  }

  void declare(Kind kind, const std::string& id, const std::string& scope) {
    drift::ds::model::Entity e;
    e.kind = kind;
    e.id = id;
    e.name = id.substr(id.find_last_of(":@") + 1);
    e.scope = scope;
    model.declare(e);
    if (!scope.empty()) model.relate({"contains", scope, id, {}, ""});
  }

  static drift::core::rules::Literal literal(LiteralForm form, const std::string& name, std::vector<drift::core::rules::Term> terms,
                                             bool negated = false) {
    drift::core::rules::Literal l;
    l.form = form;
    l.name = name;
    l.terms = std::move(terms);
    l.negated = negated;
    return l;
  }
};

TEST_F(TestRuleValidator, AWellFormedRuleResolvesWhatItNames) {
  const drift::ds::check::Resolver resolver(model);
  drift::ds::check::Facts facts(model, metamodel);
  facts.index();  // read before the validator asks them, as the evaluator does
  const drift::ds::check::DsDomain domain(metamodel, facts);
  const drift::ds::check::DsNames names(resolver);
  const drift::ds::check::DsPlaces places(facts);
  const auto checks = drift::ds::check::DsChecks::of(metamodel);
  drift::ds::check::RuleValidator validator(domain, names, places, facts, checks);
  drift::core::rules::Formula f;
  f.ranges.push_back({{"class"}, "c", "", {}});
  f.claims.push_back({literal(LiteralForm::Relation, "inherits",
                              {{"c", drift::core::rules::TermKind::Variable}, {"B", drift::core::rules::TermKind::Entity}})});
  std::vector<std::pair<std::string, std::string>> resolved;
  EXPECT_TRUE(validator.validate("p@m::r", f, resolved));
  EXPECT_EQ(resolved, (std::vector<std::pair<std::string, std::string>>{{"B", "p@m::B"}}));
  EXPECT_TRUE(validator.take().empty());
}

TEST_F(TestRuleValidator, AnUnknownRelationAndAnUnboundVariableAreFindings) {
  const drift::ds::check::Resolver resolver(model);
  drift::ds::check::Facts facts(model, metamodel);
  facts.index();  // read before the validator asks them, as the evaluator does
  const drift::ds::check::DsDomain domain(metamodel, facts);
  const drift::ds::check::DsNames names(resolver);
  const drift::ds::check::DsPlaces places(facts);
  const auto checks = drift::ds::check::DsChecks::of(metamodel);
  drift::ds::check::RuleValidator validator(domain, names, places, facts, checks);
  drift::core::rules::Formula f;
  f.ranges.push_back({{"class"}, "c", "", {}});
  f.claims.push_back({literal(LiteralForm::Relation, "befriends",
                              {{"c", drift::core::rules::TermKind::Variable}, {"x", drift::core::rules::TermKind::Variable}}),
                      literal(LiteralForm::Relation, "inherits",
                              {{"y", drift::core::rules::TermKind::Variable}, {"c", drift::core::rules::TermKind::Variable}}, true)});
  std::vector<std::pair<std::string, std::string>> resolved;
  EXPECT_FALSE(validator.validate("p@m::r", f, resolved));
  std::set<std::string> codes;
  for (const auto& finding : validator.take()) codes.insert(finding.code);
  EXPECT_EQ(codes, (std::set<std::string>{"E-RULE-UNKNOWN", "E-RULE-UNSAFE"}));
  EXPECT_TRUE(validator.take().empty());  // taken once
}

// has(x.f, v) reads a list of names: a field every kind declares otherwise is told, a list or a field no kind declares
// is read (DS-1142)
TEST_F(TestRuleValidator, HasReadsAListFieldOrOneNoKindDeclares) {
  const drift::ds::check::Resolver resolver(model);
  drift::ds::check::Facts facts(model, metamodel);
  facts.index();  // read before the validator asks them, as the evaluator does
  const drift::ds::check::DsDomain domain(metamodel, facts);
  const drift::ds::check::DsNames names(resolver);
  const drift::ds::check::DsPlaces places(facts);
  const auto checks = drift::ds::check::DsChecks::of(metamodel);
  drift::ds::check::RuleValidator validator(domain, names, places, facts, checks);
  const auto has = [](const std::string& field) {
    drift::core::rules::Term list{"c", drift::core::rules::TermKind::Variable, field};
    return literal(LiteralForm::Has, "", {list, {"\"dict\"", drift::core::rules::TermKind::Value}});
  };
  const auto ruled = [&](const std::string& field) {
    drift::core::rules::Formula f;
    f.ranges.push_back({{"method"}, "c", "", {}});
    f.claims.push_back({has(field)});
    std::vector<std::pair<std::string, std::string>> resolved;
    return validator.validate("p@m::r", f, resolved);
  };
  EXPECT_TRUE(ruled("types"));
  EXPECT_TRUE(validator.take().empty());
  EXPECT_FALSE(ruled("returns"));  // a type, never a list of names
  std::vector<drift::core::finding::Finding> told = validator.take();
  ASSERT_EQ(told.size(), 1u);
  EXPECT_EQ(told[0].code, "E-RULE-UNKNOWN");
  EXPECT_NE(told[0].message.find("c.returns with has, and no kind declares returns a list of names"), std::string::npos) << told[0].message;
  EXPECT_TRUE(ruled("ticket"));  // a field no kind declares is the design's to write
  EXPECT_TRUE(validator.take().empty());
}

}  // namespace
