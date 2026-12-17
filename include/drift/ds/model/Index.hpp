#ifndef DRIFTSPEC_MODEL_INDEX_HPP
#define DRIFTSPEC_MODEL_INDEX_HPP

#include <cstddef>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "drift/core/memory/Strings.hpp"
#include "drift/ds/model/DeclaredNames.hpp"
#include "drift/ds/model/RelationChains.hpp"
#include "drift/ds/model/RelationRange.hpp"

namespace drift {
namespace ds {
namespace model {

class Model;

/// What the model keeps beside its entities and relations so a question by identity needs no pass
/// over them (DS-171): where each relation is, by its ends and its kind; what each scope declares;
/// the declared revisions of each artefact; and what holds what, as a tree. The model keeps it in
/// step with every declare, relate and rename; nothing here is a fact of its own.
struct Indexed {
  // Each relation's ends and kind as interned names, the relations of each threaded through their positions: relating
  // one interns three names and links three positions, with no map node, key or list of its own (DS-1256).
  drift::core::memory::Strings names;  ///< every identity a relation leaves or reaches, and every relation kind
  RelationChains from;                 ///< the relations that leave an identity, in the order stated
  RelationChains to;                   ///< the relations that reach it
  RelationChains kind;                 ///< the relations of one kind
  DeclaredNames declared;              ///< what each scope declares, an artefact's revisions, a package's classes and enums by name
  // what holds what, asked only by identity: hashed, as ids share long prefixes a sorted map compares again and again
  // (DS-1236)
  std::unordered_map<std::string, std::string> parent;                 ///< what holds each entity
  std::unordered_map<std::string, std::vector<std::string>> children;  ///< what each entity holds, in the order held
  bool treeStale = true;                                               ///< the tree is built again at the next question
  // Built when first asked and dropped whenever the tree is built again (DS-506). The model keeps all of this in a
  // `mutable` member because a const reader's question fills it, with no lock: one thread at a time asks a model
  // (CST-00732-1).
  std::unordered_map<std::string, std::pair<std::size_t, std::size_t>> span;  ///< each node's enter and exit, pre-order
  std::unordered_map<std::string, std::vector<std::string>> holders;          ///< each id's chain of holders, memoised
  std::map<std::string, std::vector<std::string>> byScope;                    ///< every id by its scope, sorted (DS-931)
};

/// The one way into the model's relations (DS-171), whoever asks: the model knows none of its
/// readers. Every answer is a copy, in the order the model states the relations, so a reader can
/// neither change the model nor be left holding what a later change moves; and whoever asks here
/// says what a pass over the whole model said. Besides the relations: what a scope declares, what
/// holds what, and the declared revision of an artefact.
class Index {
 public:
  explicit Index(const Model& model) : model_(model) {}
  /// The relations that leave `id`, in the order stated.
  std::vector<Relation> from(const std::string& id) const;
  /// The relations that reach `id`, in the order stated.
  std::vector<Relation> to(const std::string& id) const;
  /// The relations of one kind that leave `id`, in the order stated: only those are copied (DS-345).
  std::vector<Relation> fromOfKind(const std::string& id, const std::string& kind) const;
  /// The relations of one kind that reach `id`, in the order stated: only those are copied (DS-345).
  std::vector<Relation> toOfKind(const std::string& id, const std::string& kind) const;
  /// The relations that leave or reach `id`, each once, in the order stated.
  std::vector<Relation> touching(const std::string& id) const;
  /// Every relation of one kind, in the order stated.
  std::vector<Relation> ofKind(const std::string& kind) const;
  /// Every relation of any of these kinds, in the order stated.
  std::vector<Relation> ofKinds(const std::vector<std::string>& kinds) const;
  /// Every relation, in the order stated: for a reader of the whole model (an export).
  std::vector<Relation> all() const;
  /// The relations that reach any of `ids`, in the order stated, handed to `visit` as read-only views into the model,
  /// never copied (CST-00030-1): for a reader that wants what arrives at a few boxes, not a pass over every relation
  /// (DS-929). Valid while the walk lasts.
  void visitReaching(const std::set<std::string>& ids, const std::function<void(const Relation&)>& visit) const;
  /// Every relation, or every one of a kind, in the order stated, handed to `visit` as a read-only view into the model,
  /// never copied (DS-735, CST-00030-1): for a reader that walks the whole list and keeps only what it copies itself.
  /// The view is valid while the walk lasts, which changes nothing in the model.
  void visitAll(const std::function<void(const Relation&)>& visit) const;
  void visitOfKind(const std::string& kind, const std::function<void(const Relation&)>& visit) const;
  /// The relations that leave `id`, in the order stated, read in place as `from` answers them copied: for a check that
  /// only looks at them (DS-1230, CST-00030-1). Valid while the walk lasts.
  void visitFrom(const std::string& id, const std::function<void(const Relation&)>& visit) const;
  /// The same answers as from, to, fromOfKind, toOfKind, ofKind and ofKinds, read in place instead of copied
  /// (DS-1258, CST-00030-1): walked with range-for, valid while the model is not changed.
  RelationRange relationsFrom(const std::string& id) const;
  RelationRange relationsTo(const std::string& id) const;
  RelationRange relationsFromOfKind(const std::string& id, const std::string& kind) const;
  RelationRange relationsToOfKind(const std::string& id, const std::string& kind) const;
  RelationRange relationsOfKind(const std::string& kind) const;
  RelationRange relationsOfKinds(const std::vector<std::string>& kinds) const;
  /// How many relations the model states.
  std::size_t count() const;
  /// The identities declared in `scope` (their scope is that one), expected ones included, by identity.
  std::vector<std::string> members(const std::string& scope) const;
  /// The identities whose scope starts with `prefix`, `prefix` itself among them, by scope and then in the model's
  /// order: a pattern finds what it may take without a pass over the model (DS-931). Built when first asked after a
  /// change, as the tree is.
  std::vector<std::string> scopedUnder(const std::string& prefix) const;
  /// The box a path names through the captures on its way (DS-894 I2, DS-950): `app@tool::memory` is the box app@tool
  /// holds with @contains under the name memory, wherever its home is, and the rest of the path is read from there,
  /// through further captures; "" when the path passes through no capture or names nothing.
  std::string throughCapture(const std::string& path) const;
  /// every entity a path through captures reaches: more than one, and the path is ambiguous (W-NAME-AMBIGUOUS)
  std::vector<std::string> throughCaptures(const std::string& path) const;
  /// What holds `id`: the box a contains relation names, else its scope when the model declares it;
  /// "" at the top. A tree: a link that would close a cycle is left out, so every walk up ends.
  std::string parent(const std::string& id) const;
  /// What `id` holds, in the order the tree was built.
  std::vector<std::string> children(const std::string& id) const;
  /// What `id` holds that is an entity of `kind` (as the language writes it: class, module...), in the order of
  /// children (DS-506).
  std::vector<std::string> childrenOfKind(const std::string& id, const std::string& kind) const;
  /// Whether `ancestor` holds `id`, directly or through others, in the tree parent and children say: O(1) by a
  /// pre-order interval of each node, numbered when first asked after a change (DS-506). Nothing descends from itself,
  /// and an id the tree does not hold descends from nothing.
  bool descends(const std::string& id, const std::string& ancestor) const;
  /// What holds `id`, then what holds that, up to the top: parent after parent, `id` itself left out; empty at the
  /// top or for an id the tree does not hold. Memoised per id (DS-506): the reference holds until the model changes.
  const std::vector<std::string>& holders(const std::string& id) const;
  /// The identity the workspace declares for an artefact written with any revision or with none;
  /// "" when nothing declares it.
  std::string revisionOf(const std::string& artefact) const;
  /// The declared classes and enums named `name` (simple, without arity) in the package `package`, by identity;
  /// expected ones are not counted (DS-336).
  std::vector<std::string> named(const std::string& package, const std::string& name) const;

 private:
  void throughCaptures(const std::string& path, int depth, std::vector<std::string>& found) const;
  std::vector<Relation> at(const RelationChains& table, const std::string& key) const;
  std::vector<Relation> atOfKind(const RelationChains& table, const std::string& key, const std::string& kind) const;
  RelationRange in(const RelationChains& table, const std::string& key, const std::string& kind) const;
  std::uint32_t first(const RelationChains& table, const std::string& key) const;                 ///< key's first position, or kEnd
  std::vector<std::size_t> positions(const RelationChains& table, const std::string& key) const;  ///< key's, in order
  void tree() const;
  void spans() const;
  const Model& model_;
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_INDEX_HPP
