#include <gtest/gtest.h>

#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/ds/check/Facts.hpp"
#include "drift/ds/check/Solver.hpp"
#include "drift/ds/check/Variables.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

using drift::ds::model::Kind;
using drift::ds::model::LiteralForm;

/// A body answered over the facts alone (DS-380): every binding that makes each literal true.
class TestSolver : public ::testing::Test {
 protected:
  const std::string kA = "p@m::A";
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

  static drift::ds::model::Literal literal(LiteralForm form, const std::string& name, std::vector<drift::ds::model::Term> terms,
                                           bool negated = false) {
    drift::ds::model::Literal l;
    l.form = form;
    l.name = name;
    l.terms = std::move(terms);
    l.negated = negated;
    return l;
  }
};

/// The answers of `body`, each as (name, text) pairs: the body solved with the slots of a formula that holds it.
std::vector<std::vector<std::pair<std::string, std::string>>> named(const drift::ds::check::Solver& solver,
                                                                    const std::vector<drift::ds::model::Literal>& body) {
  drift::ds::model::Formula formula;
  formula.where = body;
  const drift::ds::check::Variables variables(formula);
  std::vector<std::vector<std::pair<std::string, std::string>>> out;
  for (const auto& answer : solver.solve("p@m::r", body, variables, std::vector<const std::string*>(variables.size(), nullptr), false))
    out.push_back(variables.pairs(answer));
  return out;
}

TEST_F(TestSolver, ARelationBindsWhatItJoins) {
  drift::ds::check::Facts facts(model, metamodel);
  facts.index();
  const drift::ds::check::Solver solver(facts);
  const auto answers = named(solver, {literal(LiteralForm::Relation, "inherits",
                                              {{"x", drift::ds::model::TermKind::Variable}, {"y", drift::ds::model::TermKind::Variable}})});
  ASSERT_EQ(answers.size(), 1u);
  EXPECT_EQ(answers[0], (std::vector<std::pair<std::string, std::string>>{{"x", "p@m::A"}, {"y", "p@m::B"}}));
}

TEST_F(TestSolver, ANegationTestsWhatAPositiveLiteralBound) {
  drift::ds::check::Facts facts(model, metamodel);
  facts.index();
  facts.record("p@m::r", "B", "p@m::B");  // the name the rule writes, as the validator resolved it
  const drift::ds::check::Solver solver(facts);
  // the classes that do not inherit B: B itself
  const auto answers =
      named(solver, {literal(LiteralForm::Kind, "class", {{"c", drift::ds::model::TermKind::Variable}}),
                     literal(LiteralForm::Relation, "inherits",
                             {{"c", drift::ds::model::TermKind::Variable}, {"B", drift::ds::model::TermKind::Entity}}, true)});
  ASSERT_EQ(answers.size(), 1u);
  EXPECT_EQ(answers[0], (std::vector<std::pair<std::string, std::string>>{{"c", "p@m::B"}}));
}

TEST_F(TestSolver, ADefinitionAnswersWhatIsDerivedForIt) {
  drift::ds::check::Facts facts(model, metamodel);
  facts.index();
  facts.record("p@m::r", "call:d", "p@m::d");
  facts.derive("p@m::d", {&kA});
  const drift::ds::check::Solver solver(facts);
  const auto answers = named(solver, {literal(LiteralForm::Call, "d", {{"x", drift::ds::model::TermKind::Variable}})});
  ASSERT_EQ(answers.size(), 1u);
  EXPECT_EQ(answers[0], (std::vector<std::pair<std::string, std::string>>{{"x", "p@m::A"}}));
  EXPECT_TRUE(drift::ds::check::Solver::compares(LiteralForm::Less));
  EXPECT_FALSE(drift::ds::check::Solver::compares(LiteralForm::Equal));
}

/// DS-1116: the solver keeps what it compiles by the body's address, and a body freed leaves its address to the next. A
/// body written where another was is answered as itself: the address made the same on purpose, one body assigned over
/// the other, so no allocator decides whether the test sees the reuse (DS-1113's case in driftdomain).
TEST_F(TestSolver, AnswersABodyWrittenWhereAnotherWasAsThatBody) {
  drift::ds::check::Facts facts(model, metamodel);
  facts.index();
  facts.record("p@m::r", "B", "p@m::B");
  const drift::ds::check::Solver solver(facts);
  std::vector<drift::ds::model::Literal> body;  // the one place every body below is written in
  const auto count = [&](std::vector<drift::ds::model::Literal> written) {
    body = std::move(written);
    drift::ds::model::Formula formula;
    formula.where = body;
    const drift::ds::check::Variables variables(formula);
    return solver.solve("p@m::r", body, variables, std::vector<const std::string*>(variables.size(), nullptr), false).size();
  };
  const drift::ds::model::Term c{"c", drift::ds::model::TermKind::Variable};
  const drift::ds::model::Term x{"x", drift::ds::model::TermKind::Variable};
  EXPECT_EQ(count({literal(LiteralForm::Kind, "class", {c})}), 2u);
  // more literals than the body before: read past what was compiled for it
  EXPECT_EQ(count({literal(LiteralForm::Kind, "class", {c}), literal(LiteralForm::Relation, "inherits", {c, x})}), 1u);
  // as many literals, another one: what was compiled for the one before answered
  EXPECT_EQ(count({literal(LiteralForm::Kind, "class", {c}),
                   literal(LiteralForm::Relation, "inherits", {c, {"B", drift::ds::model::TermKind::Entity}}, true)}),
            1u);
}

/// DS-707: solved selectively, a body gives the same answers, and a literal that reads a field of a variable waits until
/// the variable is bound instead of binding it to the value it is compared with.
TEST_F(TestSolver, ASelectiveSolveGivesTheSameAnswersAndWaitsForWhatAFieldReads) {
  drift::ds::model::Entity open;
  open.kind = Kind::Class;
  open.id = "p@m::C";
  open.name = "C";
  open.scope = "p@m";
  open.fields["status"] = "open";
  model.declare(open);
  model.relate({"contains", "p@m", "p@m::C", {}, ""});
  model.relate({"inherits", "p@m::C", "p@m::B", {}, ""});
  drift::ds::check::Facts facts(model, metamodel);
  facts.index();
  const drift::ds::check::Solver solver(facts);
  const std::vector<drift::ds::model::Literal> body{
      literal(LiteralForm::Equal, "",
              {{"c", drift::ds::model::TermKind::Variable, "status"}, {"\"open\"", drift::ds::model::TermKind::Value}}),
      literal(LiteralForm::Kind, "class", {{"c", drift::ds::model::TermKind::Variable}}),
      literal(LiteralForm::Relation, "inherits",
              {{"c", drift::ds::model::TermKind::Variable}, {"x", drift::ds::model::TermKind::Variable}})};
  drift::ds::model::Formula formula;
  formula.where = body;
  const drift::ds::check::Variables variables(formula);
  std::vector<std::vector<std::pair<std::string, std::string>>> answers;
  for (const auto& a : solver.solve("p@m::r", body, variables, std::vector<const std::string*>(variables.size(), nullptr), false, true))
    answers.push_back(variables.pairs(a));
  ASSERT_EQ(answers.size(), 1u);
  EXPECT_EQ(answers[0], (std::vector<std::pair<std::string, std::string>>{{"c", "p@m::C"}, {"x", "p@m::B"}}));
  // the same answers as the solve in written order, for a body whose first literal binds what the others read
  const std::vector<drift::ds::model::Literal> plain{
      literal(LiteralForm::Kind, "class", {{"c", drift::ds::model::TermKind::Variable}}),
      literal(LiteralForm::Relation, "inherits",
              {{"c", drift::ds::model::TermKind::Variable}, {"x", drift::ds::model::TermKind::Variable}})};
  drift::ds::model::Formula two;
  two.where = plain;
  const drift::ds::check::Variables both(two);
  EXPECT_EQ(solver.solve("p@m::r", plain, both, std::vector<const std::string*>(both.size(), nullptr), false, true).size(),
            solver.solve("p@m::r", plain, both, std::vector<const std::string*>(both.size(), nullptr), false).size());
}

// has(x.f, v): a list field holds a value among its names, each compared whole, quoted or not (DS-1142)
TEST_F(TestSolver, AListHoldsAValueAmongItsNamesEachComparedWhole) {
  using drift::ds::check::Solver;
  EXPECT_TRUE(Solver::holds("\"str, list, dict\"", "\"dict\""));
  EXPECT_TRUE(Solver::holds("str, list, dict", "str"));
  EXPECT_FALSE(Solver::holds("\"Dictionary, dict_view\"", "\"dict\""));  // a name holds it only whole
  EXPECT_FALSE(Solver::holds("\"\"", "\"dict\""));
  EXPECT_FALSE(Solver::holds("\"dict\"", "\"\""));                    // the empty name is none
  EXPECT_TRUE(Solver::compares(drift::ds::model::LiteralForm::Has));  // a test: it binds nothing
}

}  // namespace
