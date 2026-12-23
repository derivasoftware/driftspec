#ifndef DRIFTSPEC_BIND_BINDCONTEXT_HPP
#define DRIFTSPEC_BIND_BINDCONTEXT_HPP

#include <string>
#include <utility>

#include "drift/core/parse/TreeReader.hpp"
#include "drift/ds/bind/Dispatch.hpp"
#include "drift/ds/bind/Fragment.hpp"
#include "drift/ds/bind/Notes.hpp"
#include "drift/ds/model/Identity.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace bind {

/// What binding one node is given (DS-354, DS-355): the model it declares into and the notes it leaves for the checker,
/// the only two things it writes; the reader of the file's tree; the language's metamodel; the table that binds the
/// node's children; and where the node is written, its scope and the entity that holds it. A binder writes through
/// this alone, so a file could later bind into a batch of its own. It holds no binding of its own (DS-356).
///
/// The model and the notes are its own, not a binder's: a binder reads and writes them only through the calls below
/// (DS-1255). With a fragment to record into, each call keeps what it wrote and, before it touches an entity, what
/// the model held of it; so a read a binder makes of what other files bound is recorded because there is no other
/// way to make it, and a fragment written again stands for binding the file only while every such read reads the same.
class BindContext {
 public:
  /// What a node is bound with, given whole: nothing it refers to is set later (DS-424). `record` is the fragment of
  /// the file being bound, or none when nothing is kept.
  BindContext(model::Model& model, Notes& notes, const drift::core::parse::TreeReader& reader, const model::Metamodel& metamodel,
              const Dispatch& dispatch, std::string scope, std::string owner, Fragment* record = nullptr)
      : reader(reader),
        metamodel(metamodel),
        dispatch(dispatch),
        scope(std::move(scope)),
        owner(std::move(owner)),
        model_(model),
        notes_(notes),
        record_(record) {}
  const drift::core::parse::TreeReader& reader;
  const model::Metamodel& metamodel;
  const Dispatch& dispatch;
  std::string scope;
  std::string owner;
  /// The same context for a node written in `inner` and held by `holder`.
  BindContext within(const std::string& inner, const std::string& holder) const {
    return {model_, notes_, reader, metamodel, dispatch, inner, holder, record_};
  }
  /// Where a node is written, as the model keeps it.
  drift::core::finding::Location locationOf(TSNode node) const {
    const drift::core::parse::Span s = reader.spanOf(node);
    return {reader.file().path, s.line, s.column, s.endLine, s.endColumn};  // the path copied once, as before DS-354
  }
  /// Binds the named children of `node` here, each by its binder.
  void children(TSNode node) const { dispatch.bindChildren(node, *this); }
  /// The entity declared: the one the model keeps, which may be one another file declared (DS-989).
  const model::Entity& declare(model::Entity entity) const {
    touch(entity.id);
    if (record_) record_->declared(entity);
    return model_.declare(std::move(entity));
  }
  void relate(model::Relation relation) const {
    if (record_) record_->related(relation);
    model_.relate(std::move(relation));
  }
  void report(const drift::core::finding::Finding& finding) const {
    if (record_) record_->reported(finding);
    model_.report(finding);
  }
  /// An entity already declared; null when there is none.
  const model::Entity* find(const std::string& id) const {
    touch(id);
    return model_.find(id);
  }
  /// A field of an entity the model keeps (DS-346).
  void annotate(const std::string& id, const std::string& key, const std::string& value) const {
    touch(id);
    if (record_) record_->annotated(id, key, value);
    model_.annotate(id, key, value);
  }
  /// A field of a box declared again, added up to what it says (DS-989).
  void addUp(const std::string& id, const std::string& key, const std::string& value) const {
    touch(id);
    if (record_) record_->addedUp(id, key, value);
    model_.addUp(id, key, value);
  }
  /// Where fields read after their entity is declared are written, as a member's (REQ-01772-2).
  void place(const std::string& id, const std::vector<model::FieldPlace>& written) const {
    if (written.empty()) return;
    touch(id);
    if (record_) record_->placed(id, written);
    model_.place(id, written);
  }
  /// What a later declaration says of an entity the model keeps (DS-346).
  void refine(const model::Entity& later) const {
    touch(later.id);
    if (record_) record_->refined(later);
    model_.refine(later);
  }
  /// What a rule, a definition or a table states (DS-94, DS-268).
  void state(const std::string& id, const drift::core::rules::Formula& formula) const {
    if (record_) record_->stated(id, formula);
    model_.state(id, formula);
  }
  /// The specs the files are read in: set before anything is bound, the same for every file (REQ-00906-1).
  const model::Specs& specs() const { return model_.specs(); }
  /// A spec a name written points into, and that was not read (REQ-00910-1).
  void referUnread(const std::string& spec) const {
    if (record_) record_->referredUnread(spec);
    model_.referUnread(spec);
  }
  /// A style block of the file (DS-1336).
  void style(model::StyleBlock block) const {
    if (record_) record_->styled(block);
    model_.style(std::move(block));
  }
  /// The identity of an artefact written `written` in a file at `at`: ID, or spec:ID with several specs read (REQ-00907-1).
  std::string artefact(const std::string& written, const drift::core::finding::Location& at) const {
    return specs().artefact(written, at.file);
  }
  /// A name written, for the checker to resolve. An artefact's name is its identity in the specs read (REQ-00907-1);
  /// one of a spec that was not read relates nothing and is said nowhere (REQ-00908-1).
  void refer(Reference reference) const {
    if (model::ArtefactName::matches(reference.target)) {
      const std::string named = artefact(reference.target, reference.location);
      if (named.empty()) {
        referUnread(model::Specs::specIn(reference.target));  // listed by ds query specs (REQ-00910-1)
        return;
      }
      reference.target = named;
    } else if (specs().namesUnread(reference.target)) {
      referUnread(model::Specs::specIn(reference.target));
      if (reference.reversed) {  // realised there: not unrealised here (REQ-00961-1)
        if (record_) record_->satisfiedUnread(reference.from);
        model_.satisfiedUnread(reference.from);
      }
    }
    if (record_) record_->notedReference(reference);
    notes_.references.push_back(std::move(reference));
  }
  /// A message of a behaviour, for the checker to type.
  void noteMessage(const Message& message) const {
    if (record_) record_->notedMessage(message);
    notes_.messages.push_back(message);
  }
  /// An event of a state machine, for the checker to find on its entity.
  void noteEvent(const Event& event) const {
    if (record_) record_->notedEvent(event);
    notes_.events.push_back(event);
  }

 private:
  /// Before `id` is read or written: what the model holds of it, for the fragment.
  void touch(const std::string& id) const {
    if (record_) record_->touched(id, model_.find(id));
  }
  model::Model& model_;
  Notes& notes_;
  Fragment* record_;
};

}  // namespace bind
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_BIND_BINDCONTEXT_HPP
