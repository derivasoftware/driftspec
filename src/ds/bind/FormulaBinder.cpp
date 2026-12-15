#include "drift/ds/bind/FormulaBinder.hpp"

#include <algorithm>
#include <cstring>

#include "drift/core/text/Text.hpp"
#include "drift/ds/bind/TypeTokens.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/parse/Field.hpp"

namespace drift {
namespace ds {
namespace bind {

using drift::core::parse::TreeReader;
using drift::core::text::join;
using parse::Field;

drift::core::rules::Term FormulaBinder::termOf(const drift::core::parse::TreeReader& reader, TSNode node) {
  const std::string text = reader.textOf(node);
  if (TreeReader::is(node, "field_term"))
    return {reader.fieldText(node, Field::of), drift::core::rules::TermKind::Variable, reader.fieldText(node, Field::field)};
  // name(x), id(x), kind(x): what the entity bound to x is (DS-403)
  if (TreeReader::is(node, "property_term"))
    return {reader.fieldText(node, Field::of), drift::core::rules::TermKind::Variable, "", reader.fieldText(node, Field::property)};
  // true and false are constants (DS-617): the word a field holds, as a text compares, so `c.flaky = true` reads
  // `flaky: true`; before, a bare true was a variable and bound to anything
  if (TreeReader::is(node, "boolean")) return {"\"" + text + "\"", drift::core::rules::TermKind::Value};
  if (!TreeReader::is(node, "qualified_name")) return {text, drift::core::rules::TermKind::Value};  // a number or a string: a value
  // a bare name is a variable; an entity is always written qualified (the form decides, nothing is guessed)
  return {text, model::Identity(text).isQualified() ? drift::core::rules::TermKind::Entity : drift::core::rules::TermKind::Variable};
}

std::string FormulaBinder::clauseText(const drift::core::parse::TreeReader& reader, TSNode clause) {
  const std::string text = reader.textOf(clause);
  const auto space = text.find_first_of(" \t\r\n");
  return space == std::string::npos ? "" : std::string(drift::core::text::trimWhitespace(text.substr(space)));
}

void FormulaBinder::bind(TSNode node, const BindContext& ctx, model::Entity& out_entity) const {
  drift::core::rules::Formula formula;
  const auto literals = [&](TSNode clause) {
    std::vector<drift::core::rules::Literal> out;
    const uint32_t n = ts_node_named_child_count(clause);
    for (uint32_t i = 0; i < n; ++i) {
      TSNode lit = ts_node_named_child(clause, i);
      if (!TreeReader::is(lit, "literal")) continue;
      drift::core::rules::Literal l;
      l.negated = !ts_node_is_null(ctx.reader.child(lit, Field::negated));
      l.location = ctx.locationOf(lit);
      TSNode atom = ts_node_named_child(lit, 0);
      if (TreeReader::is(atom, "relation_atom")) {
        l.form = drift::core::rules::LiteralForm::Relation;
        l.name = ctx.reader.fieldText(atom, Field::relation);
        l.terms = {termOf(ctx.reader, ctx.reader.child(atom, Field::left)), termOf(ctx.reader, ctx.reader.child(atom, Field::right))};
      } else if (TreeReader::is(atom, "kind_atom")) {
        l.name = ctx.reader.fieldText(atom, Field::kind);
        // `m is abstract`: a word no kind is named but a flag some kind declares reads the flag (DS-403)
        const bool flag = !ctx.metamodel.specNamed(l.name) && ctx.metamodel.flagNamed(l.name);
        l.form = flag ? drift::core::rules::LiteralForm::Flag : drift::core::rules::LiteralForm::Kind;
        l.terms = {termOf(ctx.reader, ctx.reader.child(atom, Field::left))};
      } else if (TreeReader::is(atom, "in_atom")) {
        l.form = drift::core::rules::LiteralForm::In;
        l.terms = {termOf(ctx.reader, ctx.reader.child(atom, Field::left)), termOf(ctx.reader, ctx.reader.child(atom, Field::right))};
      } else if (TreeReader::is(atom, "compare_atom")) {
        static const std::map<std::string, drift::core::rules::LiteralForm> kOperators = {
            {"=", drift::core::rules::LiteralForm::Equal},        {"!=", drift::core::rules::LiteralForm::NotEqual},
            {"<", drift::core::rules::LiteralForm::Less},         {"<=", drift::core::rules::LiteralForm::LessEqual},
            {">", drift::core::rules::LiteralForm::Greater},      {">=", drift::core::rules::LiteralForm::GreaterEqual},
            {"matches", drift::core::rules::LiteralForm::Matches}};
        l.form = kOperators.at(ctx.reader.fieldText(atom, Field::operator_));
        l.terms = {termOf(ctx.reader, ctx.reader.child(atom, Field::left)), termOf(ctx.reader, ctx.reader.child(atom, Field::right))};
      } else if (TreeReader::is(atom, "arg_atom")) {
        l.form = drift::core::rules::LiteralForm::Arg;
        l.name = ctx.reader.fieldText(atom, Field::parameter);
        l.terms = {termOf(ctx.reader, ctx.reader.child(atom, Field::call)), termOf(ctx.reader, ctx.reader.child(atom, Field::value))};
      } else if (TreeReader::is(atom, "has_atom")) {  // has(o.types, "dict"): a value among a list field's names (DS-1142)
        l.form = drift::core::rules::LiteralForm::Has;
        l.terms = {termOf(ctx.reader, ctx.reader.child(atom, Field::left)), termOf(ctx.reader, ctx.reader.child(atom, Field::right))};
      } else if (TreeReader::is(atom, "call_atom")) {
        l.form = drift::core::rules::LiteralForm::Call;
        l.name = ctx.reader.fieldText(atom, Field::definition);
        const uint32_t count = ts_node_child_count(atom);
        for (uint32_t j = 0; j < count; ++j) {
          TSNode arg = ts_node_child(atom, j);
          if (TreeReader::is(arg, "qualified_name") && !ts_node_field_name_for_child(atom, j)) l.terms.push_back(termOf(ctx.reader, arg));
        }
      } else {
        continue;
      }
      out.push_back(l);
    }
    return out;
  };
  // each clause line goes into its field, joined with "; ", and is kept as written with the places of its parts, in
  // the same order, so the n-th text of a field is the n-th clause of its key (DS-1019)
  const auto append = [&](const char* key, const std::string& text, TSNode clause, std::vector<drift::core::finding::Location> parts) {
    std::string& field = out_entity.fields[key];
    field += (field.empty() ? "" : "; ") + text;
    formula.written.push_back({key, ctx.locationOf(clause), std::move(parts)});
  };
  const auto placesOf = [](const std::vector<drift::core::rules::Literal>& read) {
    std::vector<drift::core::finding::Location> places;
    for (const drift::core::rules::Literal& l : read) places.push_back(l.location);
    return places;
  };
  const uint32_t count = ts_node_child_count(node);
  for (uint32_t i = 0; i < count; ++i) {
    TSNode c = ts_node_child(node, i);
    if (TreeReader::is(c, "rule_for")) {
      const uint32_t n = ts_node_named_child_count(c);
      std::vector<drift::core::finding::Location> parts;
      for (uint32_t j = 0; j < n; ++j) {
        TSNode r = ts_node_named_child(c, j);
        if (TreeReader::is(r, "range")) {
          std::vector<std::string> kinds;  // one, or several joined by | (DS-1143); a kind written again is the same kind
          for (TSNode k : ctx.reader.childrenNamed(r, Field::kind))
            if (std::find(kinds.begin(), kinds.end(), ctx.reader.textOf(k)) == kinds.end()) kinds.push_back(ctx.reader.textOf(k));
          formula.ranges.push_back(
              {std::move(kinds), ctx.reader.fieldText(r, Field::variable), ctx.reader.fieldText(r, Field::scope), ctx.locationOf(r)});
          parts.push_back(formula.ranges.back().location);
        }
      }
      append("for", clauseText(ctx.reader, c), c, parts);
    } else if (TreeReader::is(c, "rule_where")) {
      // a where right after a column that reads a variable no range gives says what that variable is, and keeps the rows
      // it finds nothing for (REQ-00754-1); any other where filters the rows
      std::vector<drift::core::rules::Literal> where = literals(c);
      const TSNode before = ts_node_prev_named_sibling(c);
      // only a where on the column's own line is the column's; one on the line under it filters the table (the Owner)
      const bool afterColumn = !ts_node_is_null(before) && TreeReader::is(before, "column") && !formula.columns.empty() &&
                               ts_node_start_point(c).row == ts_node_end_point(before).row;
      const std::string& read = afterColumn ? formula.columns.back().variable : out_entity.id;
      const bool ranged =
          std::any_of(formula.ranges.begin(), formula.ranges.end(), [&](const drift::core::rules::Range& r) { return r.variable == read; });
      const bool said = std::any_of(where.begin(), where.end(), [&](const drift::core::rules::Literal& l) {
        return std::any_of(l.terms.begin(), l.terms.end(), [&](const drift::core::rules::Term& t) {
          return t.kind == drift::core::rules::TermKind::Variable && t.text == read;
        });
      });
      if (afterColumn && !ranged && said &&
          (formula.columns.back().form == drift::core::rules::ColumnForm::Field ||
           formula.columns.back().form == drift::core::rules::ColumnForm::Property))
        formula.columns.back().body = where;
      else
        formula.filter.insert(formula.filter.end(), where.begin(), where.end());
      formula.where.insert(formula.where.end(), where.begin(), where.end());  // what is checked is checked of them all
      append("where", clauseText(ctx.reader, c), c, placesOf(where));
    } else if (TreeReader::is(c, "rule_holds") || TreeReader::is(c, "rule_never")) {
      formula.claims.push_back(literals(c));
      formula.never = TreeReader::is(c, "rule_never");
      append(formula.never ? "never" : "holds", clauseText(ctx.reader, c), c, placesOf(formula.claims.back()));
    } else if (TreeReader::is(c, "column")) {
      TSNode what = ts_node_named_child(c, ts_node_named_child_count(c) - 1);
      drift::core::rules::TableColumn column;
      column.name = ctx.reader.fieldText(c, Field::name);
      column.location = ctx.locationOf(c);
      if (TreeReader::is(what, "column_field")) {
        column.form = drift::core::rules::ColumnForm::Field;
        column.variable = ctx.reader.fieldText(what, Field::of);
        column.field = ctx.reader.fieldText(what, Field::field);
      } else if (TreeReader::is(what, "property_term")) {  // kind(r), id(r), name(r): the terms a rule reads (DS-437)
        column.form = drift::core::rules::ColumnForm::Property;
        column.variable = ctx.reader.fieldText(what, Field::of);
        column.property = ctx.reader.fieldText(what, Field::property);
      } else if (TreeReader::is(what, "column_related")) {
        column.form = drift::core::rules::ColumnForm::Related;
        column.variable = ctx.reader.fieldText(what, Field::show);
        column.body = literals(what);
      } else {
        column.form = drift::core::rules::ColumnForm::Holds;
        column.body = literals(what);
      }
      formula.columns.push_back(column);
    } else if (TreeReader::is(c, "definition_case")) {
      formula.cases.push_back(literals(c));
      append("if", clauseText(ctx.reader, c), c, placesOf(formula.cases.back()));
    } else if (TreeReader::is(c, "name") && !ts_node_field_name_for_child(node, i)) {
      formula.parameters.push_back(ctx.reader.textOf(c));  // a definition's parameters
    }
  }
  // a definition's parameters, as a names field reads back: what ds export writes of it (DS-960)
  if (!formula.parameters.empty()) out_entity.fields["parameters"] = join(formula.parameters, ", ");
  // a filter that uses a variable a column's where says needs that where with it: the rows are filtered by both
  const auto uses = [](const std::vector<drift::core::rules::Literal>& body, const std::string& variable) {
    return std::any_of(body.begin(), body.end(), [&](const drift::core::rules::Literal& l) {
      return std::any_of(l.terms.begin(), l.terms.end(), [&](const drift::core::rules::Term& t) {
        return t.kind == drift::core::rules::TermKind::Variable && t.text == variable;
      });
    });
  };
  const auto ranged = [&](const std::string& variable) {
    return std::any_of(formula.ranges.begin(), formula.ranges.end(),
                       [&](const drift::core::rules::Range& r) { return r.variable == variable; });
  };
  // columns whose wheres wait for each other's variable are solved together, as a filter
  std::vector<drift::core::rules::TableColumn*> waiting;
  for (auto& column : formula.columns)
    if (!column.body.empty() &&
        (column.form == drift::core::rules::ColumnForm::Field || column.form == drift::core::rules::ColumnForm::Property))
      waiting.push_back(&column);
  for (bool found = true; found;) {
    const auto ready = std::find_if(waiting.begin(), waiting.end(), [&](const drift::core::rules::TableColumn* column) {
      return std::none_of(waiting.begin(), waiting.end(), [&](const drift::core::rules::TableColumn* other) {
        return other != column && uses(column->body, other->variable);
      });
    });
    found = ready != waiting.end();
    if (found) waiting.erase(ready);
  }
  for (drift::core::rules::TableColumn* column : waiting) {
    formula.filter.insert(formula.filter.end(), column->body.begin(), column->body.end());
    column->body.clear();
  }
  for (bool changed = true; changed;) {
    changed = false;
    for (auto& column : formula.columns) {
      if (column.form != drift::core::rules::ColumnForm::Field && column.form != drift::core::rules::ColumnForm::Property) continue;
      bool shared = false;
      for (const auto& l : column.body)
        for (const auto& t : l.terms)
          shared = shared || (t.kind == drift::core::rules::TermKind::Variable && !ranged(t.text) && uses(formula.filter, t.text));
      if (!shared) continue;
      formula.filter.insert(formula.filter.end(), column.body.begin(), column.body.end());
      column.body.clear();
      changed = true;
    }
  }
  if (out_entity.kind == model::Kind::Diagram && formula.ranges.empty() && formula.columns.empty()) return;  // no table written
  formula.of = out_entity.kind == model::Kind::Diagram      ? drift::core::rules::FormulaOf::Table
               : out_entity.kind == model::Kind::Definition ? drift::core::rules::FormulaOf::Definition
                                                            : drift::core::rules::FormulaOf::Rule;
  ctx.state(out_entity.id, formula);
}

}  // namespace bind
}  // namespace ds
}  // namespace drift
