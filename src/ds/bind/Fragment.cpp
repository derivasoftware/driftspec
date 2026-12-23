#include "drift/ds/bind/Fragment.hpp"

#include <utility>

namespace drift {
namespace ds {
namespace bind {

Fragment::Fragment(const drift::core::parse::ParsedFile& file, std::shared_ptr<model::Names> names)
    : names_(std::move(names)), tree_(file.tree) {}

Name Fragment::heldName(const std::string& text) const { return names_->intern(text); }

WrittenPlace Fragment::heldPlace(const drift::core::finding::Location& at) const {
  return {heldName(at.file), at.line, at.column, at.endLine, at.endColumn};
}

drift::core::finding::Location Fragment::place(const WrittenPlace& at) const {
  return {text(at.file), at.line, at.column, at.endLine, at.endColumn};
}

std::vector<WrittenFieldPlace> Fragment::heldPlaces(const std::vector<model::FieldPlace>& written) const {
  std::vector<WrittenFieldPlace> out;
  out.reserve(written.size());
  for (const auto& w : written) out.push_back({heldName(w.key), heldPlace(w.location), heldPlace(w.value)});
  return out;
}

std::vector<model::FieldPlace> Fragment::places(const std::vector<WrittenFieldPlace>& held) const {
  std::vector<model::FieldPlace> out;
  out.reserve(held.size());
  for (const auto& w : held) out.push_back({text(w.key), place(w.location), place(w.value)});
  return out;
}

std::string Fragment::text(Name name) const { return std::string(names_->text(name)); }

WrittenEntity Fragment::heldEntity(const model::Entity& entity) const {
  WrittenEntity w;
  w.kind = entity.kind;
  w.id = heldName(entity.id);
  w.name = heldName(entity.name);
  w.scope = heldName(entity.scope);
  for (const auto& [key, value] : entity.fields) w.fields.emplace_back(heldName(key), value);
  w.written = heldPlaces(entity.written);
  for (const auto& flag : entity.flags) w.flags.push_back(heldName(flag));
  for (const auto& p : entity.params) w.params.push_back({heldName(p.name), heldName(p.type), p.defaultValue});
  for (const auto& a : entity.args) w.args.push_back(heldName(a));
  w.transitions = entity.transitions;
  w.rules = entity.rules;
  w.location = heldPlace(entity.location);
  w.expected = entity.expected;
  return w;
}

model::Entity Fragment::entity(const WrittenEntity& w) const {
  model::Entity e;
  e.kind = w.kind;
  e.id = text(w.id);
  e.name = text(w.name);
  e.scope = text(w.scope);
  for (const auto& [key, value] : w.fields) e.fields.emplace(text(key), value);
  e.written = places(w.written);
  for (const Name flag : w.flags) e.flags.push_back(text(flag));
  for (const auto& p : w.params) e.params.push_back({text(p.name), text(p.type), p.defaultValue});
  for (const Name a : w.args) e.args.push_back(text(a));
  e.transitions = w.transitions;
  e.rules = w.rules;
  e.location = place(w.location);
  e.expected = w.expected;
  return e;
}

void Fragment::touched(const std::string& id, const model::Entity* now) {
  const Name name = heldName(id);
  if (found_.count(name)) return;  // found before this file wrote it: what it wrote since follows from what it found
  found_.emplace(name, now ? std::optional<std::size_t>(now->fingerprint()) : std::nullopt);
}

void Fragment::wrote(WriteKind kind, std::size_t at) { order_.emplace_back(kind, at); }

void Fragment::declared(const model::Entity& entity) {
  wrote(WriteKind::Declare, entities_.size());
  entities_.push_back(heldEntity(entity));
}

void Fragment::related(const model::Relation& relation) {
  wrote(WriteKind::Relate, relations_.size());
  relations_.push_back({heldName(relation.kind), heldName(relation.from), heldName(relation.to), heldPlace(relation.location),
                        heldName(relation.multiplicity), relation.capture});
}

void Fragment::reported(const drift::core::finding::Finding& finding) {
  wrote(WriteKind::Report, findings_.size());
  findings_.push_back(finding);
}

void Fragment::annotated(const std::string& id, const std::string& key, const std::string& value) {
  wrote(WriteKind::Annotate, fields_.size());
  fields_.push_back({heldName(id), heldName(key), value});
}

void Fragment::addedUp(const std::string& id, const std::string& key, const std::string& value) {
  wrote(WriteKind::AddUp, fields_.size());
  fields_.push_back({heldName(id), heldName(key), value});
}

void Fragment::placed(const std::string& id, const std::vector<model::FieldPlace>& written) {
  wrote(WriteKind::Place, places_.size());
  places_.push_back({heldName(id), heldPlaces(written)});
}

void Fragment::refined(const model::Entity& later) {
  wrote(WriteKind::Refine, entities_.size());
  entities_.push_back(heldEntity(later));
}

void Fragment::stated(const std::string& id, const drift::core::rules::Formula& formula) {
  wrote(WriteKind::State, formulas_.size());
  formulas_.push_back({id, formula});
}

void Fragment::referredUnread(const std::string& spec) {
  wrote(WriteKind::ReferUnread, unread_.size());
  unread_.push_back(heldName(spec));
}

void Fragment::satisfiedUnread(const std::string& artefact) {
  wrote(WriteKind::SatisfiedUnread, unread_.size());
  unread_.push_back(heldName(artefact));
}

void Fragment::notedReference(const Reference& r) {
  wrote(WriteKind::Reference, references_.size());
  WrittenReference w{heldName(r.from),
                     heldName(r.target),
                     heldName(r.scope),
                     heldName(r.relation),
                     r.expectedKind,
                     heldPlace(r.location),
                     heldName(r.multiplicity),
                     {},
                     r.soft,
                     r.reversed};
  for (const auto& a : r.args) w.args.push_back(heldName(a));
  references_.push_back(std::move(w));
}

void Fragment::notedMessage(const Message& m) {
  wrote(WriteKind::Message, messages_.size());
  messages_.push_back(
      {heldName(m.sequence), heldName(m.message), heldName(m.to), heldName(m.op), m.argc, heldPlace(m.location), m.returns});
}

void Fragment::notedEvent(const Event& e) {
  wrote(WriteKind::Event, events_.size());
  events_.push_back({heldName(e.state), heldName(e.entity), heldName(e.scope), heldName(e.event), e.action, heldPlace(e.location)});
}

void Fragment::styled(const model::StyleBlock& block) {
  wrote(WriteKind::Style, styles_.size());
  styles_.push_back({heldPlace(block.location), block.text});
}

bool Fragment::holds(const drift::core::parse::ParsedFile& file, const model::Model& model) const {
  // the tree this fragment bound, still alive and the file's: a tree freed and another at its place is not it
  const std::shared_ptr<TSTree> tree = tree_.lock();
  if (!tree || tree != file.tree) return false;
  for (const auto& [id, was] : found_) {
    const model::Entity* now = model.find(names_->text(id));
    if (!now != !was) return false;
    if (now && now->fingerprint() != *was) return false;
  }
  return true;
}

void Fragment::replay(model::Model& model, Notes& notes) const {
  for (const auto& [kind, at] : order_) {
    switch (kind) {
      case WriteKind::Declare:
        model.declare(entity(entities_[at]));
        break;
      case WriteKind::Relate: {
        const WrittenRelation& r = relations_[at];
        model::Relation relation;
        relation.kind = text(r.kind);
        relation.from = text(r.from);
        relation.to = text(r.to);
        relation.location = place(r.location);
        relation.multiplicity = text(r.multiplicity);
        relation.capture = r.capture;
        model.relate(std::move(relation));
        break;
      }
      case WriteKind::Report:
        model.report(findings_[at]);
        break;
      case WriteKind::Annotate:
        model.annotate(text(fields_[at].id), text(fields_[at].key), fields_[at].value);
        break;
      case WriteKind::AddUp:
        model.addUp(text(fields_[at].id), text(fields_[at].key), fields_[at].value);
        break;
      case WriteKind::Place:
        model.place(text(places_[at].id), places(places_[at].places));
        break;
      case WriteKind::Refine:
        model.refine(entity(entities_[at]));
        break;
      case WriteKind::State:
        model.state(formulas_[at].id, formulas_[at].formula);
        break;
      case WriteKind::ReferUnread:
        model.referUnread(text(unread_[at]));
        break;
      case WriteKind::SatisfiedUnread:
        model.satisfiedUnread(text(unread_[at]));
        break;
      case WriteKind::Reference: {
        const WrittenReference& w = references_[at];
        Reference r;
        r.from = text(w.from);
        r.target = text(w.target);
        r.scope = text(w.scope);
        r.relation = text(w.relation);
        r.expectedKind = w.expectedKind;
        r.location = place(w.location);
        r.multiplicity = text(w.multiplicity);
        for (const Name a : w.args) r.args.push_back(text(a));
        r.soft = w.soft;
        r.reversed = w.reversed;
        notes.references.push_back(std::move(r));
        break;
      }
      case WriteKind::Message: {
        const WrittenMessage& w = messages_[at];
        notes.messages.push_back({text(w.sequence), text(w.message), text(w.to), text(w.op), w.argc, place(w.location), w.returns});
        break;
      }
      case WriteKind::Event: {
        const WrittenEvent& w = events_[at];
        notes.events.push_back({text(w.state), text(w.entity), text(w.scope), text(w.event), w.action, place(w.location)});
        break;
      }
      case WriteKind::Style:
        model.style({place(styles_[at].location), styles_[at].text});
        break;
    }
  }
}

}  // namespace bind
}  // namespace ds
}  // namespace drift
