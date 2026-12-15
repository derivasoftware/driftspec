#include "drift/ds/check/Evaluator.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <utility>

#include "drift/ds/check/DsChecks.hpp"
#include "drift/ds/check/SeamFactory.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace drift {
namespace ds {
namespace check {

using Bindings = std::vector<const std::string*>;
using drift::core::rules::FormulaOf;
using drift::core::rules::RuleCode;

Evaluator::Evaluator(model::Model& model, const model::Metamodel& metamodel, const Resolver& resolver, bool everyBreach)
    : model_(model),
      metamodel_(metamodel),
      facts_(model, metamodel),
      domain_(SeamFactory::domain(metamodel, facts_)),
      names_(SeamFactory::names(resolver)),
      places_(SeamFactory::places(facts_)),
      checks_(DsChecks::of(metamodel)),
      output_(SeamFactory::output(model)),
      validator_(*domain_, *names_, *places_, facts_, facts_.formulas(),
                 checks_),  // the model's own formulas, never a copy: matchesNothing keys a body by its address
      strata_(facts_, model.formulas()),
      solver_(facts_, "message"),  // the kind of DriftSpec's calls an arg literal reads
      reportsPerRule_(everyBreach ? std::numeric_limits<std::size_t>::max() : kReportsPerRule) {}

std::string Evaluator::describe(const std::vector<std::pair<std::string, std::string>>& bindings) {
  std::string out;
  for (const auto& b : bindings) out += (out.empty() ? "" : ", ") + b.first + " = " + b.second;
  return out;
}

void Evaluator::report(RuleCode code, const std::string& owner, const std::string& message, const drift::core::finding::Location& at) {
  // the rule or definition is its subject, a breach too: the breach itself carries the entities it binds (DS-426)
  found_.push_back(checks_.finding(code, owner + " " + message, at, owner));
}

std::vector<drift::core::finding::Finding> Evaluator::run() {
  if (facts_.formulas().empty()) return {};
  nameEntities();
  facts_.index();
  for (const auto& f : facts_.formulas())
    variables_.emplace(f.first, drift::core::rules::Variables(f.second));  // their slots, once (DS-381)
  for (const auto& f : facts_.formulas()) {
    std::vector<std::pair<std::string, std::string>> resolved;
    if (!validator_.validate(f.first, f.second, resolved)) invalid_.insert(f.first);
    for (const auto& r : resolved) facts_.record(f.first, r.first, r.second);                       // the one who directs writes the facts
    for (auto& p : validator_.takePatterns()) facts_.learn(f.first, p.first, std::move(p.second));  // compiled once (DS-403)
    validator_.checkVacuity(f.first, f.second);
  }
  found_ = validator_.take();
  for (const auto& d : strata_.stratify(invalid_))
    report(RuleCode::Unstratified, d, "negates itself through recursion: no order of evaluation decides it", places_->of(d));
  computeDefinitions();
  for (const auto& f : facts_.formulas())
    if (f.second.of == FormulaOf::Rule && !invalid_.count(f.first)) evaluateRule(f.first, f.second);
  for (const auto& f : facts_.formulas())  // after the rules: a table may say which of them hold
    if (f.second.of == FormulaOf::Table && !invalid_.count(f.first)) tabulate(f.first, f.second);
  std::vector<drift::core::finding::Finding> out;
  out.swap(found_);
  return out;
}

// An artefact and a top-level package have an identity of one word, which reads as a variable: here the word becomes what it
// names (REQ-00751-1)
void Evaluator::nameEntities() {
  std::map<std::string, drift::core::rules::Formula> formulas = facts_.formulas();
  for (auto& pair : formulas) {
    drift::core::rules::Formula& f = pair.second;
    std::vector<std::vector<drift::core::rules::Literal>*> bodies{&f.where};   // what is written, each once
    std::vector<std::vector<drift::core::rules::Literal>*> copies{&f.filter};  // and the parts of a table's where kept apart (REQ-00754-1)
    for (auto& c : f.claims) bodies.push_back(&c);
    for (auto& c : f.cases) bodies.push_back(&c);
    std::set<std::string> own(f.parameters.begin(), f.parameters.end());  // the formula's own variables
    for (const auto& r : f.ranges) own.insert(r.variable);
    for (auto& c : f.columns) {
      own.insert(c.variable);
      (c.form == drift::core::rules::ColumnForm::Field || c.form == drift::core::rules::ColumnForm::Property ? copies : bodies)
          .push_back(&c.body);
    }
    // in how many literals a word stands: of one case, each being alone, and of all the rest together
    const auto count = [](const std::vector<drift::core::rules::Literal>& body, std::map<std::string, int>& uses) {
      for (const auto& l : body) {
        std::set<std::string> here;
        for (const auto& t : l.terms)
          if (t.kind == drift::core::rules::TermKind::Variable) here.insert(t.text);
        for (const auto& word : here) ++uses[word];
      }
    };
    std::map<std::string, int> together;
    std::map<const std::vector<drift::core::rules::Literal>*, std::map<std::string, int>> alone;
    for (const auto& c : f.cases) count(c, alone[&c]);
    for (const auto* body : bodies)
      if (!alone.count(body)) count(*body, together);
    bool changed = false;
    bodies.insert(bodies.end(), copies.begin(), copies.end());
    for (auto* body : bodies) {
      const auto apart = alone.find(body);
      std::map<std::string, int>& uses = apart == alone.end() ? together : apart->second;
      for (auto& l : *body)
        for (auto& t : l.terms) {
          if (t.kind != drift::core::rules::TermKind::Variable || !t.field.empty() || !t.property.empty() || own.count(t.text)) continue;
          const model::Entity* e = model_.find(t.text);
          const bool declared = e && !e->expected;
          // an id is the artefact wherever it stands, one nothing declares too: the validator tells that one
          static const std::string none;
          const std::string& kind = declared ? metamodel_.nameOf(e->kind) : none;  // the model's, until T4-2 reads the facts
          const bool id = Facts::idShaped(t.text) || (declared && domain_->isConstantKind(kind));
          const bool takes = l.form == drift::core::rules::LiteralForm::Relation || l.form == drift::core::rules::LiteralForm::In ||
                             l.form == drift::core::rules::LiteralForm::Call;
          const bool compared = l.form == drift::core::rules::LiteralForm::Equal || l.form == drift::core::rules::LiteralForm::NotEqual;
          const bool reads = std::any_of(l.terms.begin(), l.terms.end(),
                                         [](const drift::core::rules::Term& o) { return !o.field.empty() || !o.property.empty(); });
          if (!(takes || (id && compared && !reads))) continue;
          // a package's name used in two literals is a variable
          if (!id && !(declared && domain_->isNamespaceKind(kind) && uses[t.text] == 1)) continue;
          t.kind = drift::core::rules::TermKind::Entity;
          changed = true;
        }
    }
    if (changed) output_->restate(pair.first, f);
  }
}

void Evaluator::computeDefinitions() {
  for (const auto& level : strata_.levels(invalid_)) {
    // a stratum where no definition reaches itself through the others is fixed in one pass, each definition after
    // those of its stratum it applies (DS-338)
    const std::vector<std::string> order = strata_.dependencyOrder(level.second);
    const bool recursive = order.empty() && !level.second.empty();
    for (const auto& d : recursive ? level.second : order)
      for (const auto& c : facts_.formulas().at(d).cases) deriveCase(d, c, nullptr);
    if (recursive) reachFixpoint(level.second);
  }
}

// one with recursion takes more: each pass solves a case once for each of its calls to a definition of the stratum, that
// call reading what the pass before found and no more, until a pass finds nothing (REQ-00755-1)
void Evaluator::reachFixpoint(const std::vector<std::string>& definitions) {
  const auto held = [this](const std::string& d) {
    const drift::core::rules::Extension* extension = facts_.derived(d);
    return extension ? extension->size() : 0;
  };
  std::map<std::string, std::size_t> from;  // where what the pass before found begins; at first, all there is
  for (const auto& d : definitions) from[d] = 0;
  for (bool found = true; found;) {
    found = false;
    std::map<std::string, std::size_t> to;
    for (const auto& d : definitions) to[d] = held(d);
    for (const auto& d : definitions) {
      for (const auto& c : facts_.formulas().at(d).cases)
        for (std::size_t i = 0; i < c.size(); ++i) {
          if (c[i].negated || c[i].form != drift::core::rules::LiteralForm::Call) continue;
          const std::string callee = facts_.definitionOf(d, c[i].name);
          const auto end = to.find(callee);
          if (end == to.end() || from[callee] == end->second) continue;
          const drift::core::rules::FreshRows fresh{i, from[callee], end->second};
          deriveCase(d, c, &fresh);
        }
    }
    for (const auto& d : definitions) found = found || held(d) > to[d];
    from = to;
  }
}

void Evaluator::deriveCase(const std::string& d, const std::vector<drift::core::rules::Literal>& body,
                           const drift::core::rules::FreshRows* fresh) {
  const drift::core::rules::Variables& variables = variables_.at(d);
  std::vector<int> parameters;  // what a tuple is made of: one answer for each is enough
  for (const auto& p : facts_.formulas().at(d).parameters) parameters.push_back(variables.slotOf(p));
  drift::core::rules::DistinctAnswers answers(parameters);
  solver_.solveDistinct(d, body, variables, answers, fresh);
  // each answer's parameters, where the solve kept them, in the order it found them (DS-885)
  facts_.deriveRows(d, answers.size() ? answers.row(0) : nullptr, answers.size(), parameters.size());
}

bool Evaluator::claimDrives(const std::string& id, const drift::core::rules::Formula& formula) const {
  // walking the ranges binds their product; the claim's side starts from its fewest facts (DS-707)
  double walked = 1;
  for (const auto& r : formula.ranges) {
    // a range over several kinds is no one kind literal the claim's side can start from: its ranges are walked (DS-1143)
    if (r.kinds.size() != 1) return false;
    std::string scope;
    if (!r.scope.empty()) facts_.constant(id, r.scope, scope);
    walked *= static_cast<double>(!scope.empty() ? facts_.ofKindIn(r.kinds.front(), scope).size() : facts_.ofKind(r.kinds.front()).size());
  }
  double fewest = -1;
  const auto consider = [&](const std::vector<drift::core::rules::Literal>& body) {
    for (const auto& l : body) {
      if (l.negated) continue;
      double n = -1;
      if (l.form == drift::core::rules::LiteralForm::Relation) {
        n = static_cast<double>(facts_.pairs(facts_.relationIndex(l.name)));
      } else if (l.form == drift::core::rules::LiteralForm::Call) {
        const std::string* definition = facts_.constantOf(id, "call:" + l.name);
        const auto* ext = facts_.derived(definition ? *definition : std::string());
        n = ext ? static_cast<double>(ext->size()) : 0;
      }
      if (n >= 0 && (fewest < 0 || n < fewest)) fewest = n;
    }
  };
  consider(formula.where);
  consider(formula.claims.front());
  return fewest >= 0 && fewest < walked;
}

std::vector<Bindings> Evaluator::breakers(const std::string& id, const drift::core::rules::Formula& formula,
                                          const drift::core::rules::Variables& variables) {
  // the body: each range as the kind it ranges over, the where, the claim; a range's scope is tested on each answer
  auto made = drives_.find(id);
  if (made == drives_.end()) {
    std::vector<drift::core::rules::Literal> body;
    for (const auto& r : formula.ranges) {
      drift::core::rules::Literal kind;
      kind.form = drift::core::rules::LiteralForm::Kind;
      kind.name = r.kinds.front();  // one kind: a range over several is walked, never driven (claimDrives)
      drift::core::rules::Term term;
      term.text = r.variable;
      term.kind = drift::core::rules::TermKind::Variable;
      kind.terms.push_back(term);
      body.push_back(kind);
    }
    body.insert(body.end(), formula.where.begin(), formula.where.end());
    body.insert(body.end(), formula.claims.front().begin(), formula.claims.front().end());
    drift::core::rules::Formula drive;
    drive.where = std::move(body);
    made = drives_.emplace(id, std::move(drive)).first;
  }
  // a subject binds the ranges' variables and the where's, as walking the ranges and solving the where binds them
  std::vector<bool> subject(variables.size(), false);
  for (const auto& r : formula.ranges) subject[variables.slotOf(r.variable)] = true;
  for (const auto& l : formula.where)
    for (const auto& t : l.terms)
      if (t.kind == drift::core::rules::TermKind::Variable && variables.slotOf(t.text) >= 0) subject[variables.slotOf(t.text)] = true;
  std::vector<std::pair<int, std::set<std::string>>> scoped;  // a scoped range: the slot, and what its scope holds
  for (const auto& r : formula.ranges) {
    if (r.scope.empty()) continue;
    std::string scope;
    facts_.constant(id, r.scope, scope);
    std::set<std::string> inside;
    if (!scope.empty()) facts_.eachRanged(r, scope, [&](const std::string* entity) { inside.insert(*entity); });
    scoped.push_back({variables.slotOf(r.variable), std::move(inside)});
  }
  std::vector<Bindings> out;
  std::set<std::vector<std::string>> seen;
  for (auto& answer : solver_.solve(id, made->second.where, variables, Bindings(variables.size(), nullptr), false, true)) {
    bool fits = true;
    for (const auto& s : scoped) fits = fits && answer[s.first] && s.second.count(*answer[s.first]);
    if (!fits) continue;
    std::vector<std::string> key;
    for (std::size_t s = 0; s < answer.size(); ++s) {
      if (!subject[s]) answer[s] = nullptr;
      key.push_back(answer[s] ? *answer[s] : std::string("\x01"));
    }
    if (seen.insert(key).second) out.push_back(std::move(answer));
  }
  return out;
}

// A rule with an error, with no one claim, or that can never match says nothing of the model (REQ-00753-1)
bool Evaluator::decided(const std::string& rule) const {
  const auto f = facts_.formulas().find(rule);
  if (f == facts_.formulas().end() || f->second.claims.size() != 1 || invalid_.count(rule)) return false;
  std::set<std::string> asked;
  return !matchesNothing(rule, f->second.where, asked) && !matchesNothing(rule, f->second.claims.front(), asked);
}

bool Evaluator::matchesNothing(const std::string& owner, const std::vector<drift::core::rules::Literal>& body,
                               std::set<std::string>& asked) const {
  if (validator_.matchesNothing(body)) return true;
  for (const auto& l : body) {
    if (l.negated || l.form != drift::core::rules::LiteralForm::Call) continue;
    const std::string definition = facts_.definitionOf(owner, l.name);
    const auto f = facts_.formulas().find(definition);
    if (f == facts_.formulas().end() || f->second.cases.empty()) continue;
    if (!asked.insert(definition).second) return true;  // asked on the way here: alone it adds nothing
    bool empty = true;
    for (const auto& c : f->second.cases) empty = empty && matchesNothing(definition, c, asked);
    asked.erase(definition);
    if (empty) return true;
  }
  return false;
}

const std::vector<const std::string*>* Evaluator::equalTo(const drift::core::rules::Range& range, const std::string& scope,
                                                          const std::vector<drift::core::rules::Literal>& filter) {
  static const std::vector<const std::string*> none;
  for (const auto& l : filter) {
    if (l.negated || l.form != drift::core::rules::LiteralForm::Equal || l.terms.size() != 2) continue;
    for (std::size_t side = 0; side < 2; ++side) {
      const drift::core::rules::Term& read = l.terms[side];
      const drift::core::rules::Term& written = l.terms[1 - side];
      if (read.kind != drift::core::rules::TermKind::Variable || read.text != range.variable || read.field.empty() ||
          !read.property.empty() || written.kind != drift::core::rules::TermKind::Value)
        continue;
      // a text, not a number: the two are equal exactly when the field reads as it is written (drift::core::rules::Solver<Facts>::compare)
      double ignored = 0;
      if (drift::core::rules::Solver<Facts>::number(written.text, ignored)) continue;
      std::string kinds;  // the kinds as one key, joined as written (DS-1143)
      for (const std::string& kind : range.kinds) kinds += (kinds.empty() ? "" : "|") + kind;
      const auto key = std::make_tuple(kinds, scope, read.field);
      auto at = equal_.find(key);
      if (at == equal_.end()) {
        at = equal_.emplace(key, std::map<std::string, std::vector<const std::string*>>()).first;
        facts_.eachRanged(range, scope, [&](const std::string* entity) {
          at->second[drift::core::rules::Solver<Facts>::asCompared(facts_.fieldOf(*entity, read.field))].push_back(entity);
        });
      }
      const auto found = at->second.find(written.text);
      return found == at->second.end() ? &none : &found->second;
    }
  }
  return nullptr;
}

void Evaluator::tabulate(const std::string& id, const drift::core::rules::Formula& formula) {
  const drift::core::rules::Variables& variables = variables_.at(id);
  const auto order = [&variables](const Bindings& a, const Bindings& b) { return variables.before(a, b); };
  std::set<Bindings, decltype(order)> subjects(order);
  std::function<void(std::size_t, const Bindings&)> range = [&](std::size_t i, const Bindings& b) {
    if (i == formula.ranges.size()) {
      for (auto& w : solver_.solve(id, formula.filter, variables, b, false)) subjects.insert(std::move(w));
      return;
    }
    const drift::core::rules::Range& r = formula.ranges[i];
    std::string scope;
    if (!r.scope.empty()) facts_.constant(id, r.scope, scope);
    const int slot = variables.slotOf(r.variable);
    // a scoped range walks only what its scope holds, read once for the evaluation (DS-503)
    const auto bind = [&](const std::string* entity) {
      Bindings next = b;
      next[slot] = entity;
      range(i + 1, next);
    };
    if (const std::vector<const std::string*>* equal = equalTo(r, scope, formula.filter)) {
      for (const std::string* entity : *equal) bind(entity);  // only those its where can keep (DS-940)
    } else {
      facts_.eachRanged(r, scope, bind);
    }
  };
  range(0, Bindings(variables.size(), nullptr));
  // a column that reads x.id where ...: a row for each x it finds, and the row kept when it finds none (REQ-00754-1)
  std::set<int> joined;  // the variables those columns say
  // a column that asks of an x its row did not find has nothing to say
  const auto missing = [&](const std::vector<drift::core::rules::Literal>& body, const Bindings& subject) {
    for (const auto& l : body)
      for (const auto& term : l.terms) {
        const int slot = term.kind == drift::core::rules::TermKind::Variable ? variables.slotOf(term.text) : -1;
        if (slot >= 0 && joined.count(slot) && !subject[static_cast<std::size_t>(slot)]) return true;
      }
    return false;
  };
  std::vector<const drift::core::rules::TableColumn*> pending;
  for (const auto& column : formula.columns)
    if (!column.body.empty() &&
        (column.form == drift::core::rules::ColumnForm::Field || column.form == drift::core::rules::ColumnForm::Property))
      pending.push_back(&column);
  while (!pending.empty()) {
    // the column whose where uses no variable another one is still to find, in whatever order they are written
    const auto waits = [&](const drift::core::rules::TableColumn* column) {
      for (const drift::core::rules::TableColumn* other : pending)
        if (other != column)
          for (const auto& l : column->body)
            for (const auto& term : l.terms)
              if (term.kind == drift::core::rules::TermKind::Variable && term.text == other->variable) return true;
      return false;
    };
    auto next = std::find_if(pending.begin(), pending.end(), [&](const drift::core::rules::TableColumn* column) { return !waits(column); });
    if (next == pending.end()) next = pending.begin();  // the binder leaves no two that wait for each other
    const drift::core::rules::TableColumn& column = **next;
    pending.erase(next);
    std::set<Bindings, decltype(order)> rows(order);
    for (const auto& subject : subjects) {
      std::vector<Bindings> found;
      if (!missing(column.body, subject)) found = solver_.solve(id, column.body, variables, subject, false);
      if (found.empty()) found.push_back(subject);
      for (auto& row : found) rows.insert(std::move(row));
    }
    subjects.clear();  // the order is a lambda: such sets merge, and are neither swapped nor assigned
    subjects.merge(rows);
    for (const auto& l : column.body)
      for (const auto& term : l.terms)
        if (term.kind == drift::core::rules::TermKind::Variable && variables.slotOf(term.text) >= 0)
          joined.insert(variables.slotOf(term.text));
  }
  drift::core::rules::Tabulated table;
  for (const auto& column : formula.columns) table.columns.push_back(column.name);
  const auto shown = [&](const std::string& entity) {  // an artefact by its id, anything else by its name
    const std::string name = facts_.fieldOf(entity, "name");
    return !name.empty() ? name : entity;
  };
  for (const auto& subject : subjects) {
    std::vector<std::string> cells, kinds;
    for (const auto& column : formula.columns) {
      std::string text, kind;
      if (column.form == drift::core::rules::ColumnForm::Field) {
        const int slot = variables.slotOf(column.variable);
        const bool bound = slot >= 0 && subject[slot];
        const std::string entity = bound ? *subject[slot] : "";
        const auto rule = column.field == "holds" ? facts_.formulas().find(entity) : facts_.formulas().end();
        if (rule != facts_.formulas().end() && rule->second.of == FormulaOf::Rule) {  // a rule: whether the model keeps it
          const bool holds = facts_.holds(entity);
          text = !holds ? "broken" : decided(entity) ? "holds" : "not evaluated";
          kind = text == "holds" ? "" : "against";
        } else if (bound) {
          text = facts_.fieldOf(entity, column.field);
        }
      } else if (column.form == drift::core::rules::ColumnForm::Property) {  // what the entity is, as a rule reads it (DS-437)
        const int slot = variables.slotOf(column.variable);
        if (slot >= 0 && subject[slot]) text = facts_.propertyOf(*subject[slot], column.property);
      } else if (missing(column.body, subject)) {
        text.clear();
      } else if (column.form == drift::core::rules::ColumnForm::Related) {
        std::set<std::string> seen;
        const int slot = variables.slotOf(column.variable);
        for (const auto& answer : solver_.solve(id, column.body, variables, subject, false)) {
          if (slot < 0 || !answer[slot] || !seen.insert(*answer[slot]).second) continue;
          text += (text.empty() ? "" : ", ") + shown(*answer[slot]);
        }
      } else {
        const bool yes = !solver_.solve(id, column.body, variables, subject, true).empty();
        text = yes ? "yes" : "no";
        kind = yes ? "" : "against";
      }
      if (text.empty()) kind = "none";
      cells.push_back(text);
      kinds.push_back(kind);
    }
    table.rows.push_back(cells);
    table.kinds.push_back(kinds);
    // the row stands for what its first for binds: a walkthrough's step lights it by that identity (DS-921)
    const int first = formula.ranges.empty() ? -1 : variables.slotOf(formula.ranges.front().variable);
    table.ids.push_back(first >= 0 && subject[first] ? *subject[first] : std::string());
  }
  output_->tabulate(id, std::move(table));
}

std::string Evaluator::through(const std::string& owner, const std::vector<drift::core::rules::Literal>& claim,
                               const drift::core::rules::Variables& variables, const Bindings& answer) const {
  std::string out;
  for (const auto& l : claim) {
    if (l.form != drift::core::rules::LiteralForm::Call || l.negated) continue;
    const std::string definition = facts_.definitionOf(owner, l.name);
    const auto f = facts_.formulas().find(definition);
    const auto v = variables_.find(definition);
    if (f == facts_.formulas().end() || v == variables_.end() || f->second.parameters.size() != l.terms.size()) continue;
    const drift::core::rules::Variables& inner = v->second;
    Bindings seed(inner.size(), nullptr);  // the definition's parameters, as the answer gives its arguments
    bool known = true;
    for (std::size_t i = 0; i < l.terms.size() && known; ++i) {
      const drift::core::rules::Term& t = l.terms[i];
      const std::string* given = nullptr;
      if (t.kind == drift::core::rules::TermKind::Variable && t.field.empty() && t.property.empty()) {
        const int slot = variables.slotOf(t.text);
        given = slot < 0 ? nullptr : answer[slot];
      } else if (t.kind == drift::core::rules::TermKind::Entity) {
        given = facts_.constantOf(owner, t.text);
      }
      const int at = inner.slotOf(f->second.parameters[i]);
      known = given && at >= 0;
      if (known) seed[at] = given;
    }
    if (!known) continue;  // an argument read from a field, or a value: the case is not looked for
    for (const auto& c : f->second.cases) {
      const auto found = solver_.solve(definition, c, inner, seed, true);
      if (found.empty()) continue;
      Bindings extra(inner.size(), nullptr);  // what the case binds beyond the parameters
      for (std::size_t s = 0; s < inner.size(); ++s)
        if (!seed[s]) extra[s] = found.front()[s];
      const auto named = inner.pairs(extra);
      if (!named.empty()) out += " (" + l.name + ": " + describe(named) + ")";
      break;
    }
  }
  return out;
}

void Evaluator::evaluateRule(const std::string& id, const drift::core::rules::Formula& formula) {
  // what the rule speaks of: every entity each range covers, its kind in its scope, the where left aside (DS-271)
  for (const drift::core::rules::Range& r : formula.ranges) {
    std::string scope;
    if (!r.scope.empty()) facts_.constant(id, r.scope, scope);
    facts_.eachRanged(r, scope, [&](const std::string* entity) { output_->speak(id, *entity); });
  }
  if (formula.claims.size() != 1) return;  // the checker says so (W-RULE-NO-CLAIM)
  const drift::core::finding::Location ruleAt = places_->of(id);
  const auto& claim = formula.claims.front();
  const drift::core::rules::Variables& variables = variables_.at(id);
  const auto order = [&variables](const Bindings& a, const Bindings& b) { return variables.before(a, b); };
  // the subjects that break the rule, in the order they are told, each with the never's answer: the claim is tried as each
  // subject is found, so one that keeps the rule is not held (REQ-00757-1)
  std::map<Bindings, Bindings, decltype(order)> breaking(order);
  const auto tryClaim = [&](Bindings subject) {
    const auto found = solver_.solve(id, claim, variables, subject, true);
    if (found.empty() == formula.never) return;
    Bindings answer = formula.never ? found.front() : Bindings();
    breaking.emplace(std::move(subject), std::move(answer));
  };
  // a never is broken only where its claim has an answer: those bindings, found from the claim's side (DS-707)
  const bool fromClaim = formula.never && claimDrives(id, formula);
  if (fromClaim)
    for (auto& b : breakers(id, formula, variables)) tryClaim(std::move(b));
  // anything else: every binding of the ranges, then of where
  std::function<void(std::size_t, const Bindings&)> range = [&](std::size_t i, const Bindings& b) {
    if (i == formula.ranges.size()) {
      for (auto& w : solver_.solve(id, formula.where, variables, b, false)) tryClaim(std::move(w));
      return;
    }
    const drift::core::rules::Range& r = formula.ranges[i];
    std::string scope;
    if (!r.scope.empty()) facts_.constant(id, r.scope, scope);
    const int slot = variables.slotOf(r.variable);
    // a scoped range walks only what its scope holds, read once for the evaluation (DS-503)
    const auto bind = [&](const std::string* entity) {
      if (b[slot] && *b[slot] != *entity) return;
      Bindings next = b;
      next[slot] = entity;
      range(i + 1, next);
    };
    facts_.eachRanged(r, scope, bind);
  };
  if (!fromClaim) range(0, Bindings(variables.size(), nullptr));
  // a warning rule marks what is pending: its breaches are told and leave the check passing (DS-1146)
  const RuleCode code =
      facts_.fieldOf(id, domain_->severityField()) == domain_->warningValue() ? RuleCode::BrokenWarning : RuleCode::Broken;
  std::size_t broken = 0;
  for (const auto& broke : breaking) {
    const Bindings& subject = broke.first;
    const bool answered = formula.never;
    Bindings witness(variables.size(), nullptr);  // what the never's answer binds beyond the subject
    if (answered)
      for (std::size_t s = 0; s < variables.size(); ++s)
        if (!subject[s]) witness[s] = broke.second[s];
    const std::vector<std::pair<std::string, std::string>> named = variables.pairs(subject);
    const std::vector<std::pair<std::string, std::string>> beyond = variables.pairs(witness);
    const drift::core::finding::Location first = formula.ranges.empty()
                                                     ? drift::core::finding::Location{}
                                                     : places_->of(*subject[variables.slotOf(formula.ranges.front().variable)]);
    const drift::core::finding::Location at = !first.file.empty() ? first : ruleAt;
    output_->breach(id, {named, formula.never ? beyond : std::vector<std::pair<std::string, std::string>>{},
                         at});  // every breach is kept, the findings stop at a few
    if (++broken > reportsPerRule_) continue;
    std::string message = "is broken";
    if (!named.empty()) message += " for " + describe(named);
    if (formula.never && !beyond.empty()) message += ": " + describe(beyond);
    if (formula.never && answered) message += through(id, claim, variables, broke.second);
    // the finding sits on what breaks the rule, the first thing it ranges over (a call in its sequence,
    // a class in its file), so the reader lands there; the message names the rule
    report(code, id, message, at);
    for (const auto* pairs : {&named, &beyond})  // what breaks it; RuleCheck keeps the declared (DS-1121)
      for (const auto& p : *pairs) found_.back().bound.push_back(p.second);
  }
  if (broken > reportsPerRule_) report(code, id, "is broken " + std::to_string(broken - reportsPerRule_) + " more times", ruleAt);
}

}  // namespace check
}  // namespace ds
}  // namespace drift
