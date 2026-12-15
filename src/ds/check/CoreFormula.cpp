#include "drift/ds/check/CoreFormula.hpp"

#include <vector>

namespace drift {
namespace ds {
namespace check {

namespace r = drift::core::rules;

r::Literal CoreFormula::toCore(const model::Literal& literal) {
  r::Literal out;
  out.form = static_cast<r::LiteralForm>(literal.form);
  out.negated = literal.negated;
  out.name = literal.name;
  out.location = literal.location;
  out.terms.reserve(literal.terms.size());
  for (const auto& t : literal.terms) out.terms.push_back({t.text, static_cast<r::TermKind>(t.kind), t.field, t.property});
  return out;
}

model::Literal CoreFormula::toDs(const r::Literal& literal) {
  model::Literal out;
  out.form = static_cast<model::LiteralForm>(literal.form);
  out.negated = literal.negated;
  out.name = literal.name;
  out.location = literal.location;
  out.terms.reserve(literal.terms.size());
  for (const auto& t : literal.terms) out.terms.push_back({t.text, static_cast<model::TermKind>(t.kind), t.field, t.property});
  return out;
}

r::Formula CoreFormula::toCore(const model::Formula& formula) {
  const auto body = [](const std::vector<model::Literal>& in) {
    std::vector<r::Literal> out;
    out.reserve(in.size());
    for (const auto& l : in) out.push_back(toCore(l));
    return out;
  };
  r::Formula out;
  for (const auto& range : formula.ranges) out.ranges.push_back({range.kinds, range.variable, range.scope, range.location});
  out.where = body(formula.where);
  out.filter = body(formula.filter);
  for (const auto& claim : formula.claims) out.claims.push_back(body(claim));
  out.never = formula.never;
  out.parameters = formula.parameters;
  for (const auto& c : formula.cases) out.cases.push_back(body(c));
  for (const auto& c : formula.columns)
    out.columns.push_back({c.name, static_cast<r::ColumnForm>(c.form), c.variable, c.field, c.property, body(c.body), c.location});
  for (const auto& w : formula.written) out.written.push_back({w.key, w.location, w.parts});
  out.of = formula.of;
  return out;
}

model::Formula CoreFormula::toDs(const r::Formula& formula) {
  const auto body = [](const std::vector<r::Literal>& in) {
    std::vector<model::Literal> out;
    out.reserve(in.size());
    for (const auto& l : in) out.push_back(toDs(l));
    return out;
  };
  model::Formula out;
  for (const auto& range : formula.ranges) out.ranges.push_back({range.kinds, range.variable, range.scope, range.location});
  out.where = body(formula.where);
  out.filter = body(formula.filter);
  for (const auto& claim : formula.claims) out.claims.push_back(body(claim));
  out.never = formula.never;
  out.parameters = formula.parameters;
  for (const auto& c : formula.cases) out.cases.push_back(body(c));
  for (const auto& c : formula.columns)
    out.columns.push_back({c.name, static_cast<model::ColumnForm>(c.form), c.variable, c.field, c.property, body(c.body), c.location});
  for (const auto& w : formula.written) out.written.push_back({w.key, w.location, w.parts});
  out.of = formula.of;
  return out;
}

}  // namespace check
}  // namespace ds
}  // namespace drift
