#include "drift/ds/check/RuleValidator.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/ds/check/Solver.hpp"
#include "drift/ds/model/Spelling.hpp"

namespace drift {
namespace ds {
namespace check {

using Form = model::LiteralForm;

void RuleValidator::report(model::Code code, const std::string& owner, const std::string& message,
                           const drift::core::finding::Location& at) {
  found_.push_back(metamodel_.finding(code, owner + " " + message, at, owner));  // the formula is its subject (DS-426)
}

std::vector<std::pair<std::string, std::regex>> RuleValidator::takePatterns() {
  std::vector<std::pair<std::string, std::regex>> out;
  out.swap(patterns_);
  return out;
}

std::vector<drift::core::finding::Finding> RuleValidator::take() {
  std::vector<drift::core::finding::Finding> out;
  out.swap(found_);
  return out;
}

// Everything a formula names exists in the metamodel or the model, every definition it applies takes
// that many arguments, and every variable is bound by a positive literal before anything tests it.
bool RuleValidator::validate(const std::string& id, const model::Formula& formula,
                             std::vector<std::pair<std::string, std::string>>& out_resolved) {
  model::Kind kind;
  if (!facts_.kindOf(id, kind)) return false;
  const std::string written = facts_.scopeOf(id);
  bool ok = true;
  std::set<std::string> bound;
  std::set<std::string> told;  // the variables said to be unbound: each is said once, not again for what follows (DS-776)
  for (const auto& range : formula.ranges) {
    for (const std::string& kind : range.kinds)
      if (!metamodel_.specNamed(kind)) {
        report(model::Code::E_RULE_UNKNOWN, id, "ranges over '" + kind + "', which is no kind of the language", range.location);
        ok = false;
      }
    if (!range.scope.empty()) {
      const std::string scope = resolver_.resolve(range.scope, written);
      if (scope.empty()) {
        // inside a spec that was not read: the rule cannot be decided, and says nothing (REQ-00961-1)
        if (!facts_.intoUnread(range.scope))
          report(model::Code::E_RULE_UNKNOWN, id, "ranges inside '" + range.scope + "', which nothing declares", range.location);
        ok = false;
      }
      out_resolved.push_back({range.scope, scope});
    }
    bound.insert(range.variable);
  }
  const std::vector<std::string> ranged(bound.begin(), bound.end());
  // a where is followed by every claim and every column, so a variable it shares with one of them is used again
  std::vector<std::vector<model::Literal>> all = formula.claims;
  std::vector<std::string> named = ranged;
  all.push_back(formula.where);
  for (const auto& column : formula.columns) {
    if (column.form != model::ColumnForm::Field && column.form != model::ColumnForm::Property)
      all.push_back(column.body);  // theirs is in the where already
    named.push_back(column.variable);
  }
  if (kind == model::Kind::Diagram) {
    ok = validateBody(id, formula.where, usedAgain(all, named), bound, told, out_resolved) && ok;
    for (const auto& column : formula.columns) {
      std::set<std::string> inColumn = bound;
      std::set<std::string> toldInColumn = told;
      if (column.form != model::ColumnForm::Field &&
          column.form != model::ColumnForm::Property)  // a field column says what it is in the where
        ok = validateBody(id, column.body, usedAgain({formula.where, column.body}, {column.variable}), inColumn, toldInColumn,
                          out_resolved) &&
             ok;
    }
  } else if (kind == model::Kind::Rule) {
    ok = validateBody(id, formula.where, usedAgain(all, named), bound, told, out_resolved) && ok;
    for (const auto& claim : formula.claims) {
      std::set<std::string> inClaim = bound;
      std::set<std::string> toldInClaim = told;
      ok = validateBody(id, claim, usedAgain({formula.where, claim}, ranged), inClaim, toldInClaim, out_resolved) && ok;
    }
  } else {
    const std::string name = facts_.fieldOf(id, "name");
    // what a rule reads of an entity, and has(x.f, v): never a definition (DS-403, DS-1142)
    if (name == "name" || name == "id" || name == "kind" || name == "has") {
      report(model::Code::E_RULE_RESERVED, id,
             "takes the name '" + name + "', which a rule reads as " + (name == "has" ? std::string("has(x.f, v)") : name + "(x)") +
                 ": name it otherwise",
             facts_.locationOf(id));
      ok = false;
    }
    for (const auto& c : formula.cases) {
      std::set<std::string> inCase;
      std::set<std::string> toldInCase;
      ok = validateBody(id, c, usedAgain({c}, formula.parameters), inCase, toldInCase, out_resolved) && ok;
      for (const auto& p : formula.parameters) {
        if (inCase.count(p) || toldInCase.count(p) || c.empty()) continue;
        report(model::Code::E_RULE_UNSAFE, id,
               "leaves its parameter '" + p + "' unbound in one of its cases: name it in a positive literal", c.front().location);
        ok = false;
      }
    }
  }
  return ok;
}

// The pattern a value matches is a string, compiled here once for every binding the solver will test (DS-403); one
// that does not compile is a finding at the literal, and the formula is not evaluated.
bool RuleValidator::validatePattern(const std::string& id, const model::Literal& l) {
  const model::Term& pattern = l.terms[1];
  const std::string& written = pattern.text;
  if (pattern.kind != model::TermKind::Value || written.size() < 2 || written.front() != '"' || written.back() != '"') {
    report(model::Code::E_RULE_PATTERN, id, "matches against '" + written + "', which is no string: write the pattern in quotes",
           l.location);
    return false;
  }
  try {
    patterns_.push_back({written, std::regex(written.substr(1, written.size() - 2), std::regex::ECMAScript)});
  } catch (const std::regex_error& e) {
    report(model::Code::E_RULE_PATTERN, id, "matches against " + written + ", which does not compile: " + e.what(), l.location);
    return false;
  }
  return true;
}

// has(x.f, v) reads a list of names: a field some kind declares, as none declares it a list, can never hold v among
// its names (DS-1142); one no kind declares and the design writes is read as written
bool RuleValidator::validateList(const std::string& id, const model::Literal& l) {
  const std::string& field = l.terms[0].field;
  bool declared = false;
  bool list = false;
  for (const auto& kind : metamodel_.kinds())
    if (const model::FieldSpec* spec = metamodel_.fieldOf(kind.kind, field)) {
      declared = true;
      list = list || spec->type == model::FieldType::Names;
    }
  if (!declared || list) return true;
  report(model::Code::E_RULE_UNKNOWN, id,
         "reads " + l.terms[0].text + "." + field + " with has, and no kind declares " + field + " a list of names", l.location);
  return false;
}

bool RuleValidator::joinsAtEnd(const model::RelationSpec& spec, model::Kind kind, bool from) {
  if (!spec.pairs.empty()) {
    for (const auto& p : spec.pairs)
      if ((from ? p.first : p.second) == kind) return true;
    return false;
  }
  const auto& ends = from ? spec.from : spec.to;
  return ends.empty() || std::find(ends.begin(), ends.end(), kind) != ends.end();
}

// A relation literal whose end is bound to a kind the relation never leaves or reaches can never match: a rule
// that rests on it is decided by vacuity, always holding or never broken (DS-213). Reported, not refused.
void RuleValidator::checkVacuity(const std::string& id, const model::Formula& formula) {
  std::map<std::string, model::Kind> kindOf;  // variable -> the kind its range or a kind literal binds it to
  for (const auto& r : formula.ranges)        // a range over several kinds gives its variable none of them (DS-1143)
    if (const model::KindSpec* k = r.kinds.size() == 1 ? metamodel_.specNamed(r.kinds.front()) : nullptr) kindOf[r.variable] = k->kind;
  std::vector<const std::vector<model::Literal>*> bodies{&formula.where};
  for (const auto& c : formula.claims) bodies.push_back(&c);
  const auto learn = [&](const std::vector<model::Literal>& body) {
    for (const auto& l : body)
      if (l.form == Form::Kind && !l.negated && !l.terms.empty() && l.terms[0].kind == model::TermKind::Variable)
        if (const model::KindSpec* k = metamodel_.specNamed(l.name)) kindOf.emplace(l.terms[0].text, k->kind);
  };
  for (const auto* body : bodies) learn(*body);
  const std::map<std::string, model::Kind> shared = kindOf;
  const std::size_t together = bodies.size();
  for (const auto& c : formula.cases) bodies.push_back(&c);
  const std::string scope = facts_.scopeOf(id);
  const auto kindOfTerm = [&](const model::Term& t, model::Kind* out) {
    if (t.kind == model::TermKind::Value) return false;
    if (t.kind == model::TermKind::Variable) {
      const auto it = kindOf.find(t.text);
      if (it == kindOf.end()) return false;
      *out = it->second;
      return true;
    }
    return facts_.kindOf(resolver_.resolve(t.text, scope), *out);
  };
  for (std::size_t b = 0; b < bodies.size(); ++b) {
    const auto* body = bodies[b];
    if (b >= together) {  // each case of a definition is alone: what a variable is in one says nothing of another
      kindOf = shared;
      learn(*body);
    }
    for (const auto& l : *body) {
      if (l.form != Form::Relation || l.terms.size() != 2) continue;
      const model::RelationSpec* spec = metamodel_.relationOf(l.name);
      if (!spec) continue;
      for (int end = 0; end < 2; ++end) {
        model::Kind kind;
        if (!kindOfTerm(l.terms[end], &kind) || joinsAtEnd(*spec, kind, end == 0)) continue;
        if (!l.negated) empty_.insert(body);  // a not that matches nothing is always true, and leaves the rest to be tested
        found_.push_back(metamodel_.finding(model::Code::W_RULE_NEVER_MATCHES,
                                            id + " writes '" + l.terms[0].text + " " + l.name + " " + l.terms[1].text + "', and " + l.name +
                                                (end == 0 ? " never leaves " : " never reaches ") + metamodel_.nameOf(kind) + " (" +
                                                l.terms[end].text + "): the literal matches nothing",
                                            l.location, id));
        break;
      }
    }
  }
}

// The field that exists, declared by a kind or written, one letter from `field`; "" when there is none. A field of
// fewer than three letters is too short to tell a misspelling from another word.
std::string RuleValidator::misspelt(const std::string& field) const {
  if (field.size() < 3) return "";
  std::set<std::string> known = facts_.writtenFields();
  known.insert({"name", "id"});
  for (const auto& kind : metamodel_.kinds())
    for (const auto& f : kind.fields)
      if (f.name.find('*') == std::string::npos) known.insert(f.name);  // a family (local.*) is no one name
  for (const auto& k : known)
    if (k.size() >= 3 && model::Spelling::oneEditApart(field, k)) return k;
  return "";
}

// A field no kind declares and no entity writes, when it looks like a misspelling, and a value no kind's closed field
// takes, can never be read (REQ-00752-1)
bool RuleValidator::validateRead(const std::string& id, const model::Literal& l) {
  bool ok = true;
  const auto tell = [&](const std::string& message) {
    report(model::Code::E_RULE_UNKNOWN, id, message, l.location);
    ok = false;
  };
  for (const auto& t : l.terms) {
    if (t.kind != model::TermKind::Variable || (t.field.empty() && t.property != "kind")) continue;
    bool declared = t.field == "name" || t.field == "id";
    bool closed = !declared;  // every kind that declares the field closes it
    std::set<std::string> values;
    for (const auto& kind : metamodel_.kinds()) {
      if (t.property == "kind") {
        declared = true;
        values.insert(metamodel_.nameOf(kind.kind));
      } else if (const model::FieldSpec* spec = metamodel_.fieldOf(kind.kind, t.field)) {
        declared = true;
        closed = closed && !spec->values.empty() && spec->type != model::FieldType::Names;
        values.insert(spec->values.begin(), spec->values.end());
      }
    }
    if (!declared) {
      // a field nobody writes may come later: it is told only when it looks like a misspelling of one that exists (Owner)
      if (!facts_.written(t.field)) {
        const std::string near = misspelt(t.field);
        if (!near.empty())
          tell("reads the field '" + t.field + "', which no kind declares and nothing writes: it looks like a misspelling of '" + near +
               "'");
      }
      continue;
    }
    if (!closed || (l.form != Form::Equal && l.form != Form::NotEqual)) continue;
    for (const auto& other : l.terms) {
      if (other.kind != model::TermKind::Value || other.text.size() < 3 || other.text.front() != '"') continue;
      const std::string value = other.text.substr(1, other.text.size() - 2);
      if (!values.count(value) && !facts_.written(t.field, value))  // a value the design writes can be, closed or not
        tell("compares " + (t.field.empty() ? "kind(" + t.text + ")" : t.text + "." + t.field) + " with \"" + value +
             "\", which it never is");
    }
  }
  return ok;
}

std::set<std::string> RuleValidator::usedAgain(const std::vector<std::vector<model::Literal>>& bodies,
                                               const std::vector<std::string>& named) {
  std::map<std::string, int> uses;  // in how many literals, or as a name of the formula's own
  for (const auto& name : named) ++uses[name];
  for (const auto& body : bodies)
    for (const auto& l : body) {
      std::set<std::string> here;
      for (const auto& t : l.terms)
        if (t.kind == model::TermKind::Variable) here.insert(t.text);
      for (const auto& name : here) ++uses[name];
    }
  std::set<std::string> out;
  for (const auto& use : uses)
    if (use.second > 1) out.insert(use.first);
  return out;
}

// A name no definition in scope declares may be one declared elsewhere: a table, written outside every package, reaches
// a package's definition by its identity (DS-1144). The finding says how to write it, each identity in the model's order.
std::string RuleValidator::declaredElsewhere(const std::string& name) const {
  std::vector<std::string> declared;
  for (const auto& f : facts_.formulas())
    if (facts_.kindIs(f.first, model::Kind::Definition) && facts_.fieldOf(f.first, "name") == name) declared.push_back(f.first);
  if (declared.empty()) return "";
  std::string out = "; it is declared as " + declared.front();
  for (std::size_t i = 1; i < declared.size(); ++i) out += (i + 1 == declared.size() ? " and " : ", ") + declared[i];
  return out;
}

bool RuleValidator::validateBody(const std::string& id, const std::vector<model::Literal>& body, const std::set<std::string>& again,
                                 std::set<std::string>& out_bound, std::set<std::string>& out_told,
                                 std::vector<std::pair<std::string, std::string>>& out_resolved) {
  bool ok = true;
  const std::string scope = facts_.scopeOf(id);
  for (const auto& l : body) {
    if (l.form == Form::Relation && !metamodel_.relationOf(l.name)) {
      report(model::Code::E_RULE_UNKNOWN, id, "names the relation '" + l.name + "', which the metamodel does not declare", l.location);
      ok = false;
    } else if (l.form == Form::Kind && !metamodel_.specNamed(l.name)) {
      report(model::Code::E_RULE_UNKNOWN, id, "names the kind '" + l.name + "', which is no kind of the language", l.location);
      ok = false;
    } else if (l.form == Form::Matches) {
      ok = validatePattern(id, l) && ok;
    } else if (l.form == Form::Has) {
      ok = validateList(id, l) && ok;
    } else if (l.form == Form::Call) {
      const std::string d = resolver_.resolve(l.name, scope);
      if (d.empty() || !facts_.kindIs(d, model::Kind::Definition)) {
        report(model::Code::E_RULE_UNKNOWN, id,
               "applies '" + l.name + "', which no definition in scope declares" + declaredElsewhere(l.name), l.location);
        ok = false;
      } else {
        out_resolved.push_back({"call:" + l.name, d});
        const auto it = facts_.formulas().find(d);
        const std::size_t arity = it == facts_.formulas().end() ? 0 : it->second.parameters.size();
        if (arity != l.terms.size()) {
          report(model::Code::E_RULE_ARITY, id,
                 "applies " + d + " to " + std::to_string(l.terms.size()) + " arguments; it takes " + std::to_string(arity), l.location);
          found_.back().bound = {d};  // the definition; RuleCheck keeps the declared (DS-1121)
          ok = false;
        }
      }
    }
    ok = validateRead(id, l) && ok;
    for (const auto& t : l.terms) {
      if (t.kind != model::TermKind::Entity) continue;
      const std::string entity = resolver_.resolve(t.text, scope);
      if (entity.empty() || (Facts::idShaped(t.text) && !facts_.declared(entity))) {
        // a name of a spec that was not read: the rule cannot be decided, and says nothing (REQ-00961-1)
        if (!facts_.intoUnread(t.text))
          report(model::Code::E_RULE_UNKNOWN, id, "names '" + t.text + "', which nothing declares", l.location);
        ok = false;
      }
      out_resolved.push_back({t.text, entity});
    }
  }
  // safety: what positive literals bind, to a fixpoint; any variable left is never out_bound
  const auto known = [&](const model::Term& t) { return t.kind != model::TermKind::Variable || out_bound.count(t.text); };
  // r.status and name(x) read a text: a word that an = compares with one and nothing else uses is no variable, but a
  // text without its quotes (REQ-00750-1)
  const auto reads = [](const model::Term& t) { return !t.field.empty() || !t.property.empty(); };
  for (bool changed = true; changed;) {
    changed = false;
    for (const auto& l : body) {
      if (l.negated || Solver::compares(l.form)) continue;
      const bool binds = l.form == Form::Relation || l.form == Form::Kind || l.form == Form::Call || l.form == Form::Arg ||
                         std::any_of(l.terms.begin(), l.terms.end(), known);  // in and = bind one side from the other
      if (!binds) continue;
      const bool text = l.form == Form::Equal && std::any_of(l.terms.begin(), l.terms.end(), reads);
      // name(x) and x.field read what x is bound to and never bind x: the entity comes from a positive literal (DS-403, REQ-00349-1)
      for (const auto& t : l.terms)
        if (t.kind == model::TermKind::Variable && t.property.empty() && t.field.empty() && (!text || again.count(t.text)) &&
            out_bound.insert(t.text).second)
          changed = true;
    }
  }
  for (const auto& l : body)
    for (const auto& t : l.terms)
      if (!known(t) && out_told.insert(t.text).second) {
        report(model::Code::E_RULE_UNSAFE, id,
               "leaves the variable '" + t.text + "' unbound: a negation or a comparison tests only what a positive literal binds" +
                   (!reads(t) && std::any_of(l.terms.begin(), l.terms.end(), reads) ? "; if it is a text, write \"" + t.text + "\"" : ""),
               l.location);
        ok = false;
      }
  return ok;
}

}  // namespace check
}  // namespace ds
}  // namespace drift
