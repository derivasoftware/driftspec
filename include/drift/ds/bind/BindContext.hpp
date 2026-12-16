#ifndef DRIFTSPEC_BIND_BINDCONTEXT_HPP
#define DRIFTSPEC_BIND_BINDCONTEXT_HPP

#include <string>
#include <utility>

#include "drift/core/parse/TreeReader.hpp"
#include "drift/ds/bind/Dispatch.hpp"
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
struct BindContext {
  /// What a node is bound with, given whole: nothing it refers to is set later (DS-424).
  BindContext(model::Model& model, Notes& notes, const drift::core::parse::TreeReader& reader, const model::Metamodel& metamodel,
              const Dispatch& dispatch, std::string scope, std::string owner)
      : model(model),
        notes(notes),
        reader(reader),
        metamodel(metamodel),
        dispatch(dispatch),
        scope(std::move(scope)),
        owner(std::move(owner)) {}

  model::Model& model;
  Notes& notes;
  const drift::core::parse::TreeReader& reader;
  const model::Metamodel& metamodel;
  const Dispatch& dispatch;
  std::string scope;
  std::string owner;

  /// The same context for a node written in `inner` and held by `holder`.
  BindContext within(const std::string& inner, const std::string& holder) const {
    return {model, notes, reader, metamodel, dispatch, inner, holder};
  }
  /// Where a node is written, as the model keeps it.
  drift::core::finding::Location locationOf(TSNode node) const {
    const drift::core::parse::Span s = reader.spanOf(node);
    return {reader.file().path, s.line, s.column, s.endLine, s.endColumn};  // the path copied once, as before DS-354
  }
  /// Binds the named children of `node` here, each by its binder.
  void children(TSNode node) const { dispatch.bindChildren(node, *this); }

  const model::Entity& declare(model::Entity entity) const { return model.declare(std::move(entity)); }
  void relate(model::Relation relation) const { model.relate(std::move(relation)); }
  void report(const drift::core::finding::Finding& finding) const { model.report(finding); }
  /// An entity already declared; null when there is none.
  const model::Entity* find(const std::string& id) const { return model.find(id); }
  /// A field of an entity the model keeps (DS-346).
  void annotate(const std::string& id, const std::string& key, const std::string& value) const { model.annotate(id, key, value); }
  /// A field of a box declared again, added up to what it says (DS-989).
  void addUp(const std::string& id, const std::string& key, const std::string& value) const { model.addUp(id, key, value); }
  /// What a later declaration says of an entity the model keeps (DS-346).
  void refine(const model::Entity& later) const { model.refine(later); }
  /// What a rule, a definition or a table states (DS-94, DS-268).
  void state(const std::string& id, const drift::core::rules::Formula& formula) const { model.state(id, formula); }
  /// The identity of an artefact written `written` in a file at `at`: ID, or spec:ID with several specs read (REQ-00907-1).
  std::string artefact(const std::string& written, const drift::core::finding::Location& at) const {
    return model.specs().artefact(written, at.file);
  }
  /// A name written, for the checker to resolve. An artefact's name is its identity in the specs read (REQ-00907-1);
  /// one of a spec that was not read relates nothing and is said nowhere (REQ-00908-1).
  void refer(Reference reference) const {
    if (model::ArtefactName::matches(reference.target)) {
      const std::string named = artefact(reference.target, reference.location);
      if (named.empty()) {
        model.referUnread(model::Specs::specIn(reference.target));  // listed by ds query specs (REQ-00910-1)
        return;
      }
      reference.target = named;
    } else if (model.specs().namesUnread(reference.target)) {
      model.referUnread(model::Specs::specIn(reference.target));
      if (reference.reversed) model.satisfiedUnread(reference.from);  // realised there: not unrealised here (REQ-00961-1)
    }
    notes.references.push_back(std::move(reference));
  }
  /// A message of a behaviour, for the checker to type.
  void noteMessage(const Message& message) const { notes.messages.push_back(message); }
  /// An event of a state machine, for the checker to find on its entity.
  void noteEvent(const Event& event) const { notes.events.push_back(event); }
};

}  // namespace bind
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_BIND_BINDCONTEXT_HPP
