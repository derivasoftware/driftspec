#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/ds/check/CoreFormula.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

namespace m = drift::ds::model;
namespace r = drift::core::rules;

/// A formula copied into the core's form and back is the one written (DS-1201 T4-0).
class TestCoreFormula : public ::testing::Test {
 protected:
  static m::Literal literal(m::LiteralForm form, const std::string& name, std::vector<m::Term> terms, bool negated = false) {
    m::Literal l;
    l.form = form;
    l.name = name;
    l.terms = std::move(terms);
    l.negated = negated;
    l.location.file = "/w/r.ds";
    l.location.line = 7;
    return l;
  }
  static m::Formula table() {
    m::Formula f;
    f.ranges.push_back({{"function", "method"}, "f", "p@m", {"/w/r.ds", 2, 3, 2, 9}});
    f.where.push_back(literal(m::LiteralForm::Equal, "", {{"f", m::TermKind::Variable, "status"}, {"\"open\"", m::TermKind::Value}}));
    f.filter.push_back(literal(m::LiteralForm::Has, "", {{"f", m::TermKind::Variable, "types"}, {"int", m::TermKind::Value}}, true));
    f.claims.push_back({literal(m::LiteralForm::Relation, "calls", {{"f", m::TermKind::Variable}, {"p@m::g", m::TermKind::Entity}})});
    f.never = true;
    f.parameters = {"x", "y"};
    f.cases.push_back({literal(m::LiteralForm::Kind, "class", {{"x", m::TermKind::Variable, "", "kind"}})});
    f.columns.push_back({"callers", m::ColumnForm::Related, "g", "", "", {literal(m::LiteralForm::Relation, "calls", {})}, {"/w/r.ds", 5}});
    f.written.push_back({"for", {"/w/r.ds", 2}, {{"/w/r.ds", 2, 7, 9}}});
    f.of = r::FormulaOf::Table;
    return f;
  }
};

TEST_F(TestCoreFormula, EveryPartCopiesIntoTheCoresFormAndBackUnchanged) {
  const m::Formula written = table();
  const r::Formula core = drift::ds::check::CoreFormula::toCore(written);
  ASSERT_EQ(core.ranges.size(), 1u);
  EXPECT_EQ(core.ranges[0].kinds, (std::vector<std::string>{"function", "method"}));
  EXPECT_EQ(core.ranges[0].location.endColumn, 9);
  ASSERT_EQ(core.filter.size(), 1u);
  EXPECT_EQ(core.filter[0].form, r::LiteralForm::Has);
  EXPECT_TRUE(core.filter[0].negated);
  EXPECT_EQ(core.where[0].terms[0].field, "status");
  EXPECT_EQ(core.cases[0][0].terms[0].property, "kind");
  EXPECT_EQ(core.columns[0].form, r::ColumnForm::Related);
  EXPECT_EQ(core.of, r::FormulaOf::Table);
  EXPECT_TRUE(core.never);

  const m::Formula back = drift::ds::check::CoreFormula::toDs(core);
  EXPECT_EQ(back.ranges[0].variable, written.ranges[0].variable);
  EXPECT_EQ(back.ranges[0].scope, written.ranges[0].scope);
  EXPECT_EQ(back.where[0].terms[1].text, "\"open\"");
  EXPECT_EQ(back.where[0].terms[1].kind, m::TermKind::Value);
  EXPECT_EQ(back.claims[0][0].name, "calls");
  EXPECT_EQ(back.claims[0][0].terms[1].kind, m::TermKind::Entity);
  EXPECT_EQ(back.claims[0][0].location.line, 7);
  EXPECT_EQ(back.parameters, written.parameters);
  EXPECT_EQ(back.columns[0].name, "callers");
  EXPECT_EQ(back.columns[0].body.size(), 1u);
  EXPECT_EQ(back.columns[0].location.line, 5);
  ASSERT_EQ(back.written.size(), 1u);
  EXPECT_EQ(back.written[0].key, "for");
  EXPECT_EQ(back.written[0].parts[0].column, 7);
  EXPECT_EQ(back.of, r::FormulaOf::Table);
  EXPECT_TRUE(back.never);
}

}  // namespace
