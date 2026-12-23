#ifndef DRIFTSPEC_BIND_FRAGMENT_HPP
#define DRIFTSPEC_BIND_FRAGMENT_HPP

#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Notes.hpp"
#include "drift/ds/bind/Written.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace bind {

/// What binding one file did, kept beside its parsed tree (DS-1255): every write it made into the model and the notes,
/// in the order it made them, and what the model held of each entity the file touched before it wrote any. A later
/// version whose file is the same parsed tree, in the same specs, and whose model holds those entities as they were
/// found, writes the same: the binders are deterministic and read the model only through the bind context, which
/// records here. So the fragment is written again in place of binding the file, and the model ends as the single pass
/// leaves it, up to one assumption: an entity found is kept as its 64-bit fingerprint, so two that differ but share it
/// would be taken for the same (accidental, about 1e-13 over a whole history). The file itself is
/// compared exactly: a workspace keeps a file's parsed tree exactly while its text is byte for byte the same.
///
/// It holds its own values, never the model's: what repeats as names in the run's store, the rest as text.
class Fragment {
 public:
  /// The fragment of `file`, empty until it binds: the file kept as its parsed tree, held weakly; its names held in
  /// `names`, the store of the run its models share (DS-1322).
  Fragment(const drift::core::parse::ParsedFile& file, std::shared_ptr<model::Names> names);

  /// Before a read or a write of `id`: what the model holds of it, kept the first time the file touches it.
  void touched(const std::string& id, const model::Entity* now);
  // each write the file makes, after the ones before it
  void declared(const model::Entity& entity);
  void related(const model::Relation& relation);
  void reported(const drift::core::finding::Finding& finding);
  void annotated(const std::string& id, const std::string& key, const std::string& value);
  void addedUp(const std::string& id, const std::string& key, const std::string& value);
  void placed(const std::string& id, const std::vector<model::FieldPlace>& written);
  void refined(const model::Entity& later);
  void stated(const std::string& id, const drift::core::rules::Formula& formula);
  void referredUnread(const std::string& spec);
  void satisfiedUnread(const std::string& artefact);
  void notedReference(const Reference& reference);
  void notedMessage(const Message& message);
  void notedEvent(const Event& event);
  void styled(const model::StyleBlock& block);

  /// Whether writing this fragment into `model` is binding `file` there: the same parsed tree, and every entity the
  /// file touched held by the model as the file found it (by its fingerprint).
  bool holds(const drift::core::parse::ParsedFile& file, const model::Model& model) const;
  /// Its writes, again, into `model` and `notes`, in their order.
  void replay(model::Model& model, Notes& notes) const;

 private:
  void wrote(WriteKind kind, std::size_t at);
  Name heldName(const std::string& text) const;
  WrittenPlace heldPlace(const drift::core::finding::Location& at) const;
  drift::core::finding::Location place(const WrittenPlace& at) const;
  std::vector<WrittenFieldPlace> heldPlaces(const std::vector<model::FieldPlace>& written) const;
  std::vector<model::FieldPlace> places(const std::vector<WrittenFieldPlace>& held) const;
  std::string text(Name name) const;
  WrittenEntity heldEntity(const model::Entity& entity) const;
  model::Entity entity(const WrittenEntity& written) const;

  std::shared_ptr<model::Names> names_;                   ///< the run's name store: what its names are held in
  std::weak_ptr<TSTree> tree_;                            ///< the file's parsed tree: the same one only while the text is the same
  std::map<Name, std::optional<std::size_t>> found_;      ///< by identity: none, or the entity's fingerprint as found
  std::vector<std::pair<WriteKind, std::size_t>> order_;  ///< each write: what it was, and where its value is
  std::vector<WrittenEntity> entities_;                   ///< declared and refined
  std::vector<WrittenRelation> relations_;
  std::vector<drift::core::finding::Finding> findings_;
  std::vector<WrittenField> fields_;   ///< annotated and added up
  std::vector<WrittenPlaces> places_;  ///< where fields read after their entity are written
  std::vector<WrittenFormula> formulas_;
  std::vector<Name> unread_;  ///< specs referred to unread, artefacts satisfied there
  std::vector<WrittenReference> references_;
  std::vector<WrittenMessage> messages_;
  std::vector<WrittenEvent> events_;
  std::vector<WrittenStyle> styles_;
};

}  // namespace bind
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_BIND_FRAGMENT_HPP
