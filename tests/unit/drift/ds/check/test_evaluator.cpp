#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/ds/check/Evaluator.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

using drift::core::rules::LiteralForm;
using drift::ds::model::Kind;

/// The evaluator alone (REQ-00096-1): a model built by hand, a formula stated on it, the rule decided.
class TestEvaluator : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    declare(Kind::Package, "p", "");
    declare(Kind::Module, "p@m", "p");
    declare(Kind::Class, "p@m::A", "p@m");
    declare(Kind::Class, "p@m::B", "p@m");
    declare(Kind::Rule, "p@m::r", "p@m");
    model.relate({"inherits", "p@m::A", "p@m::B", {}, ""});
  }

  void declare(Kind kind, const std::string& id, const std::string& scope) {
    drift::ds::model::Entity e;
    e.kind = kind;
    e.id = id;
    e.scope = scope;
    model.declare(e);
    if (!scope.empty()) model.relate({"contains", scope, id, {}, ""});
  }

  static drift::core::rules::Literal literal(LiteralForm form, const std::string& name, std::vector<drift::core::rules::Term> terms) {
    drift::core::rules::Literal l;
    l.form = form;
    l.name = name;
    l.terms = std::move(terms);
    return l;
  }

  std::vector<std::string> broken() {
    const drift::ds::check::Resolver resolver(model);  // the evaluator needs names resolved, not a checker (DS-125)
    std::vector<std::string> out;
    for (const auto& f : drift::ds::check::Evaluator(model, metamodel, resolver).run())
      if (f.code == "E-RULE-BROKEN") out.push_back(f.message);
    return out;
  }
};

TEST_F(TestEvaluator, ANeverIsBrokenByEachBindingWithAnAnswer) {
  drift::core::rules::Formula f;
  f.ranges.push_back({{"class"}, "c", "p@m", {}});
  f.never = true;
  f.claims.push_back({literal(LiteralForm::Relation, "inherits",
                              {{"c", drift::core::rules::TermKind::Variable}, {"x", drift::core::rules::TermKind::Variable}})});
  model.state("p@m::r", f);
  EXPECT_EQ(broken(), (std::vector<std::string>{"p@m::r is broken for c = p@m::A: x = p@m::B"}));
}

// Regression (DS-127): a model a syntax error left half bound can say a holds b and b holds a; the
// evaluator kept walking that cycle for ever, and the language server hung on a half-typed file.
TEST_F(TestEvaluator, AContainmentCycleEndsTheWalksInsteadOfLoopingForEver) {
  model.relate({"contains", "p@m::A", "p@m", {}, ""});  // m holds A, and now A holds m
  drift::core::rules::Formula f;
  f.ranges.push_back({{"class"}, "c", "p@m", {}});
  f.never = true;
  f.claims.push_back(
      {literal(LiteralForm::In, "", {{"x", drift::core::rules::TermKind::Variable}, {"c", drift::core::rules::TermKind::Variable}}),
       literal(LiteralForm::In, "", {{"c", drift::core::rules::TermKind::Variable}, {"y", drift::core::rules::TermKind::Variable}})});
  model.state("p@m::r", f);
  (void)broken();  // it ends: what it answers on a model this broken does not matter
  SUCCEED();
}

TEST_F(TestEvaluator, AHoldsIsBrokenByEachBindingWithNoAnswer) {
  drift::core::rules::Formula f;
  f.ranges.push_back({{"class"}, "c", "p@m", {}});
  f.claims.push_back(
      {literal(LiteralForm::In, "",
               {{"c", drift::core::rules::TermKind::Variable}, {"p", drift::core::rules::TermKind::Entity}})});  // every class of m is in p
  model.state("p@m::r", f);
  EXPECT_TRUE(broken().empty());
}

// DS-707: a never whose ranges bind more than its claim's facts is answered from the claim's side, each step from the
// literal with the fewest answers; what breaks it is what walking the ranges finds, and a where that reads a field of a
// range's variable waits for that variable instead of binding it to the value it compares with.
TEST_F(TestEvaluator, ANeverAnsweredFromItsClaimsSideIsBrokenByWhatWalkingItsRangesFinds) {
  for (const char* id : {"p@m::C", "p@m::D"}) {
    drift::ds::model::Entity e;
    e.kind = Kind::Class;
    e.id = id;
    e.scope = "p@m";
    if (e.id == "p@m::C") e.fields["status"] = "open";  // A and D say nothing, so only C is open
    model.declare(e);
    model.relate({"contains", "p@m", id, {}, ""});
  }
  model.relate({"inherits", "p@m::C", "p@m::D", {}, ""});
  drift::core::rules::Formula f;
  f.ranges.push_back({{"class"}, "c", "p@m", {}});  // 4 by 4 bindings to walk, 2 pairs inherits answers from
  f.ranges.push_back({{"class"}, "x", "p@m", {}});
  f.where.push_back(literal(LiteralForm::Equal, "",
                            {{"c", drift::core::rules::TermKind::Variable, "status"}, {"\"open\"", drift::core::rules::TermKind::Value}}));
  f.never = true;
  f.claims.push_back({literal(LiteralForm::Relation, "inherits",
                              {{"c", drift::core::rules::TermKind::Variable}, {"x", drift::core::rules::TermKind::Variable}})});
  model.state("p@m::r", f);
  EXPECT_EQ(broken(), (std::vector<std::string>{"p@m::r is broken for c = p@m::C, x = p@m::D"}));
}

}  // namespace
