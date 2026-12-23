#include "drift/ds/export/JsonExport.hpp"

#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Walkthroughs.hpp"

namespace drift {
namespace ds {
namespace exporter {

void JsonExport::location(const drift::core::finding::Location& l, drift::core::emit::ISink& out_sink) {
  out_sink.beginRecord().field("column").integer(l.column);
  if (l.endLine > 0) out_sink.field("end").beginRecord().field("column").integer(l.endColumn).field("line").integer(l.endLine).endRecord();
  out_sink.field("file").value(l.file).field("line").integer(l.line).endRecord();
}

void JsonExport::texts(const std::vector<std::string>& texts, drift::core::emit::ISink& out_sink) {
  out_sink.beginList();
  for (const auto& t : texts) out_sink.value(t);
  out_sink.endList();
}

void JsonExport::pairs(const std::vector<std::pair<std::string, std::string>>& pairs, drift::core::emit::ISink& out_sink) {
  out_sink.beginList();
  for (const auto& p : pairs) out_sink.beginList().value(p.first).value(p.second).endList();
  out_sink.endList();
}

void JsonExport::clauses(const drift::core::rules::Formula& formula, drift::core::emit::ISink& out_sink) {
  out_sink.field("clauses").beginList();
  for (const drift::core::rules::WrittenClause& c : formula.written) {
    out_sink.beginRecord().field("key").value(c.key).field("location");
    location(c.location, out_sink);
    out_sink.field("parts").beginList();
    for (const auto& place : c.parts) location(place, out_sink);
    out_sink.endList().endRecord();
  }
  out_sink.endList();
}

void JsonExport::entity(const model::Entity& e, const model::Model& model, drift::core::emit::ISink& out_sink) const {
  out_sink.beginRecord();
  // a rule's or a definition's clauses, where ds places its findings about them (DS-1019); a table's are its columns
  const auto formula = model.formulas().find(e.id);
  if ((e.kind == model::Kind::Rule || e.kind == model::Kind::Definition) && formula != model.formulas().end())
    clauses(formula->second, out_sink);
  out_sink.field("expected").boolean(e.expected).field("fields").beginRecord();
  // a std::map, in byte order; a machine's rules and transitions, records, take their places among them (DS-384), and
  // so do a callable's or a template's parameters, beside the params text the binder writes (DS-1053)
  const auto records = [&](const std::string& name) {
    if (name == "param_records") paramRecords(e.params, out_sink);
    if (name == "rules") machineRules(e.rules, out_sink);
    if (name == "transitions") machineTransitions(e.transitions, out_sink);
  };
  std::vector<std::string> structured;
  if (!e.params.empty()) structured.push_back("param_records");
  if (!e.rules.empty()) structured.push_back("rules");
  if (!e.transitions.empty()) structured.push_back("transitions");
  std::size_t next = 0;
  for (const auto& f : e.fields) {
    for (; next < structured.size() && structured[next] < f.first; ++next) records(structured[next]);
    out_sink.field(f.first).value(f.second);
  }
  for (; next < structured.size(); ++next) records(structured[next]);
  out_sink.endRecord().field("flags");
  texts(e.flags, out_sink);
  out_sink.field("id").value(e.id).field("kind").value(metamodel_.nameOf(e.kind)).field("location");
  location(e.location, out_sink);
  out_sink.field("name").value(e.name).field("scope").value(e.scope).endRecord();
}

// each field where it is written and where its value is, in the order written (REQ-01772-1)
void JsonExport::places(const std::vector<model::FieldPlace>& written, drift::core::emit::ISink& out_sink) const {
  out_sink.beginList();
  for (const model::FieldPlace& f : written) {
    out_sink.beginRecord().field("key").value(f.key).field("location");
    location(f.location, out_sink);
    out_sink.field("value");
    location(f.value, out_sink);
    out_sink.endRecord();
  }
  out_sink.endList();
}

// each parameter as the binder read it: its name, its type when written, and its default when it has one (DS-1053)
void JsonExport::paramRecords(const std::vector<model::Param>& params, drift::core::emit::ISink& out_sink) {
  out_sink.field("param_records").beginList();
  for (const model::Param& p : params) {
    out_sink.beginRecord();
    if (!p.defaultValue.empty()) out_sink.field("default").value(p.defaultValue);
    out_sink.field("name").value(p.name);
    if (!p.type.empty()) out_sink.field("type").value(p.type);
    out_sink.endRecord();
  }
  out_sink.endList();
}

void JsonExport::machineTransitions(const std::vector<model::WrittenTransition>& transitions, drift::core::emit::ISink& out_sink) {
  out_sink.field("transitions").beginList();
  for (const model::WrittenTransition& t : transitions) {
    out_sink.beginRecord();
    if (!t.action.empty()) out_sink.field("action").value(t.action);
    out_sink.field("event").value(t.event).field("from").value(t.from);
    if (!t.guard.empty()) out_sink.field("guard").value(t.guard);
    out_sink.field("to").value(t.to).endRecord();
  }
  out_sink.endList();
}

void JsonExport::machineRules(const std::vector<model::WrittenRule>& rules, drift::core::emit::ISink& out_sink) {
  out_sink.field("rules").beginList();
  for (const model::WrittenRule& r : rules) {
    out_sink.beginRecord().field("literals").beginList();
    for (const model::RuleLiteral& l : r.literals) {
      out_sink.beginRecord().field("left").value(l.left);
      if (l.negated) out_sink.field("negated").boolean(true);
      if (!l.op.empty()) out_sink.field("op").value(l.op).field("right").value(l.right);
      out_sink.endRecord();
    }
    out_sink.endList().field("state").value(r.state).endRecord();
  }
  out_sink.endList();
}

void JsonExport::relation(const model::Relation& r, drift::core::emit::ISink& out_sink) {
  out_sink.beginRecord().field("from").value(r.from).field("kind").value(r.kind).field("location");
  location(r.location, out_sink);
  if (!r.multiplicity.empty()) out_sink.field("multiplicity").value(r.multiplicity);
  out_sink.field("to").value(r.to).endRecord();
}

void JsonExport::relations(const std::vector<model::Relation>& relations, drift::core::emit::ISink& out_sink) const {
  out_sink.beginList();
  for (const auto& r : relations) relation(r, out_sink);
  out_sink.endList();
}

void JsonExport::findings(const std::vector<drift::core::finding::Finding>& findings, drift::core::emit::ISink& out_sink) const {
  out_sink.beginList();
  for (const auto& f : findings) {
    out_sink.beginRecord().field("code").value(f.code).field("location");
    location(f.location, out_sink);
    out_sink.field("message").value(f.message).field("severity").value(metamodel_.severityOf(f.severity).name);
    if (!f.subject.empty()) out_sink.field("subject").value(f.subject);  // what it is about, when it says (DS-426)
    out_sink.endRecord();
  }
  out_sink.endList();
}

void JsonExport::breaches(const model::Model& model, drift::core::emit::ISink& out_sink) {
  out_sink.beginRecord();
  for (const auto& rule : model.breaches()) {  // a std::map: in byte order
    out_sink.field(rule.first).beginList();
    for (const auto& b : rule.second) {
      out_sink.beginRecord().field("bindings");
      pairs(b.bindings, out_sink);
      out_sink.field("location");
      location(b.location, out_sink);
      out_sink.field("witness");
      pairs(b.witness, out_sink);
      out_sink.endRecord();
    }
    out_sink.endList();
  }
  out_sink.endRecord();
}

void JsonExport::kindNames(const std::vector<model::Kind>& kinds, drift::core::emit::ISink& out_sink) const {
  out_sink.beginList();
  for (model::Kind k : kinds) out_sink.value(metamodel_.nameOf(k));
  out_sink.endList();
}

void JsonExport::metamodel(drift::core::emit::ISink& out_sink) const {
  out_sink.beginRecord().field("kinds").beginList();
  for (const auto& k : metamodel_.kinds()) {
    // its fields in byte order: what the kind is part of first (DS-427)
    out_sink.beginRecord().field("category").value(model::Metamodel::categoryName(k.category)).field("fields").beginList();
    for (const auto& f : k.fields) {
      out_sink.beginRecord().field("meaning").value(f.meaning).field("name").value(f.name);
      out_sink.field("source").value(metamodel_.fieldSourceName(f.source)).field("type").value(metamodel_.fieldTypeName(f.type));
      out_sink.field("values");
      texts(f.values, out_sink);
      out_sink.endRecord();
    }
    out_sink.endList().field("flags");
    texts(k.flags, out_sink);
    out_sink.field("kind").value(metamodel_.nameOf(k.kind)).field("meaning").value(k.meaning);
    out_sink.field("ordered").boolean(k.ordered).field("parents");  // its children known by their place (DS-1058, DS-1094)
    kindNames(k.parents, out_sink);
    out_sink.field("top").boolean(k.top).endRecord();
  }
  out_sink.endList().field("relations").beginList();
  for (const auto& r : metamodel_.relations()) {
    out_sink.beginRecord().field("derived").boolean(r.derived).field("from");  // ds makes it, no file writes it (DS-1094)
    kindNames(r.from, out_sink);
    out_sink.field("kind").value(r.kind).field("meaning").value(r.meaning);
    if (!r.pairs.empty()) {  // the pairs of kinds it may join, when it says them
      out_sink.field("pairs").beginList();
      for (const auto& p : r.pairs) out_sink.beginList().value(metamodel_.nameOf(p.first)).value(metamodel_.nameOf(p.second)).endList();
      out_sink.endList();
    }
    out_sink.field("to");
    kindNames(r.to, out_sink);
    out_sink.endRecord();
  }
  out_sink.endList().endRecord();
}

void JsonExport::render(const model::Model& model, drift::core::emit::ISink& out_sink) const {
  // what breaks each rule, structured (DS-108): a reader lights it without reading the findings' prose
  out_sink.beginRecord().field("breaches");
  breaches(model, out_sink);
  out_sink.field("coverage");
  findings(model.coverage(), out_sink);
  out_sink.field("entities").beginList();
  for (const auto& pair : model.entities()) entity(pair.second, model, out_sink);
  out_sink.endList().field("findings");
  findings(model.findings(), out_sink);
  // who wrote it and in which shape: a reader can tell a document it does not know (DS-278)
  out_sink.field("format").integer(1).field("metamodel");
  metamodel(out_sink);
  out_sink.field("relations");
  relations(model.index().all(), out_sink);
  out_sink.field("version").value(metamodel_.version());
  const std::vector<model::Walkthrough> walks = model::Walkthroughs::of(model);
  if (!walks.empty()) {  // a workspace with none is written as it was (DS-471)
    out_sink.field("walkthroughs");
    walkthroughs(walks, out_sink);
  }
  out_sink.endRecord();
}

// each walkthrough by identity, its steps in order, every key in byte order (DS-471)
void JsonExport::walkthroughs(const std::vector<model::Walkthrough>& walks, drift::core::emit::ISink& out_sink) {
  out_sink.beginList();
  for (const auto& w : walks) {
    out_sink.beginRecord().field("id").value(w.id).field("name").value(w.name).field("steps").beginList();
    for (const auto& s : w.steps) {
      out_sink.beginRecord().field("at").value(s.at).field("diagram").value(s.diagram).field("focus");
      texts(s.focus, out_sink);
      out_sink.field("highlight");
      texts(s.highlight, out_sink);
      out_sink.field("id").value(s.id).field("n").integer(s.n).field("scenario").value(s.scenario).field("show").value(s.show);
      out_sink.field("text").value(s.text).field("title").value(s.title).endRecord();
    }
    out_sink.endList().field("title").value(w.title).endRecord();
  }
  out_sink.endList();
}

}  // namespace exporter
}  // namespace ds
}  // namespace drift
