#include "drift/ds/bind/Fragment.hpp"

#include <utility>

namespace drift {
namespace ds {
namespace bind {

Fragment::Fragment(const drift::core::parse::ParsedFile& file) : tree_(file.tree) {}

void Fragment::touched(const std::string& id, const model::Entity* now) {
  if (found_.count(id)) return;  // found before this file wrote it: what it wrote since follows from what it found
  found_.emplace(id, now ? std::optional<std::size_t>(now->fingerprint()) : std::nullopt);
}

void Fragment::wrote(WriteKind kind, std::size_t at) { order_.emplace_back(kind, at); }

void Fragment::declared(const model::Entity& entity) {
  wrote(WriteKind::Declare, entities_.size());
  entities_.push_back(entity);
}

void Fragment::related(const model::Relation& relation) {
  wrote(WriteKind::Relate, relations_.size());
  relations_.push_back({relation.kind, relation.from, relation.to, relation.location, relation.multiplicity, relation.capture});
}

void Fragment::reported(const drift::core::finding::Finding& finding) {
  wrote(WriteKind::Report, findings_.size());
  findings_.push_back(finding);
}

void Fragment::annotated(const std::string& id, const std::string& key, const std::string& value) {
  wrote(WriteKind::Annotate, fields_.size());
  fields_.push_back({id, key, value});
}

void Fragment::addedUp(const std::string& id, const std::string& key, const std::string& value) {
  wrote(WriteKind::AddUp, fields_.size());
  fields_.push_back({id, key, value});
}

void Fragment::refined(const model::Entity& later) {
  wrote(WriteKind::Refine, entities_.size());
  entities_.push_back(later);
}

void Fragment::stated(const std::string& id, const drift::core::rules::Formula& formula) {
  wrote(WriteKind::State, formulas_.size());
  formulas_.push_back({id, formula});
}

void Fragment::referredUnread(const std::string& spec) {
  wrote(WriteKind::ReferUnread, names_.size());
  names_.push_back(spec);
}

void Fragment::satisfiedUnread(const std::string& artefact) {
  wrote(WriteKind::SatisfiedUnread, names_.size());
  names_.push_back(artefact);
}

void Fragment::notedReference(const Reference& reference) {
  wrote(WriteKind::Reference, notes_.references.size());
  notes_.references.push_back(reference);
}

void Fragment::notedMessage(const Message& message) {
  wrote(WriteKind::Message, notes_.messages.size());
  notes_.messages.push_back(message);
}

void Fragment::notedEvent(const Event& event) {
  wrote(WriteKind::Event, notes_.events.size());
  notes_.events.push_back(event);
}

bool Fragment::holds(const drift::core::parse::ParsedFile& file, const model::Model& model) const {
  // the tree this fragment bound, still alive and the file's: a tree freed and another at its place is not it
  const std::shared_ptr<TSTree> tree = tree_.lock();
  if (!tree || tree != file.tree) return false;
  for (const auto& [id, was] : found_) {
    const model::Entity* now = model.find(id);
    if (!now != !was) return false;
    if (now && now->fingerprint() != *was) return false;
  }
  return true;
}

void Fragment::replay(model::Model& model, Notes& notes) const {
  for (const auto& [kind, at] : order_) {
    switch (kind) {
      case WriteKind::Declare:
        model.declare(entities_[at]);
        break;
      case WriteKind::Relate: {
        const WrittenRelation& r = relations_[at];
        model::Relation relation;
        relation.kind = r.kind;
        relation.from = r.from;
        relation.to = r.to;
        relation.location = r.location;
        relation.multiplicity = r.multiplicity;
        relation.capture = r.capture;
        model.relate(std::move(relation));
        break;
      }
      case WriteKind::Report:
        model.report(findings_[at]);
        break;
      case WriteKind::Annotate:
        model.annotate(fields_[at].id, fields_[at].key, fields_[at].value);
        break;
      case WriteKind::AddUp:
        model.addUp(fields_[at].id, fields_[at].key, fields_[at].value);
        break;
      case WriteKind::Refine:
        model.refine(entities_[at]);
        break;
      case WriteKind::State:
        model.state(formulas_[at].id, formulas_[at].formula);
        break;
      case WriteKind::ReferUnread:
        model.referUnread(names_[at]);
        break;
      case WriteKind::SatisfiedUnread:
        model.satisfiedUnread(names_[at]);
        break;
      case WriteKind::Reference:
        notes.references.push_back(notes_.references[at]);
        break;
      case WriteKind::Message:
        notes.messages.push_back(notes_.messages[at]);
        break;
      case WriteKind::Event:
        notes.events.push_back(notes_.events[at]);
        break;
    }
  }
}

}  // namespace bind
}  // namespace ds
}  // namespace drift
