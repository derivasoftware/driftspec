#ifndef DRIFTSPEC_BIND_BINDER_HPP
#define DRIFTSPEC_BIND_BINDER_HPP

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/AnnotationBinder.hpp"
#include "drift/ds/bind/BindContext.hpp"
#include "drift/ds/bind/Dispatch.hpp"
#include "drift/ds/bind/ExtensionBinder.hpp"
#include "drift/ds/bind/FieldBinder.hpp"
#include "drift/ds/bind/FormulaBinder.hpp"
#include "drift/ds/bind/Fragment.hpp"
#include "drift/ds/bind/INodeBinder.hpp"
#include "drift/ds/bind/MemberBinder.hpp"
#include "drift/ds/bind/MemberBodyBinder.hpp"
#include "drift/ds/bind/Notes.hpp"
#include "drift/ds/bind/SignatureBinder.hpp"
#include "drift/ds/bind/TypeBinder.hpp"
#include "drift/ds/bind/TypeTokens.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace bind {

/// Walks the syntax trees of a workspace and declares its entities (R1-R5, R9). Each construct of the language goes to
/// its binder by the dispatch table (DS-353), the binders built once with the binder and the table with the first file
/// it binds, from the grammar that file was parsed with (DS-374).
class Binder {
 public:
  /// Binds into `model`, reading the language from `metamodel` (DS-341): what an annotation means, which ones it knows.
  Binder(model::Model& model, const model::Metamodel& metamodel);
  Binder(const Binder&) = delete;  // the binders hold the parts it owns, and the table points at the binders
  /// Binds `file`; with a fragment to record into, keeps there what binding it wrote and found (DS-1255).
  void bind(const drift::core::parse::ParsedFile& file, Fragment* record = nullptr);
  /// Writes `fragment` again in place of binding its file: what binding it wrote, in the same order (DS-1255).
  void replay(const Fragment& fragment);

  /// What binding leaves for the checker (DS-354): the checker reads this, never the binder.
  const Notes& notes() const { return notes_; }
  /// The same, handed over when binding is done: the notes are moved out, not copied (DS-885).
  Notes takeNotes() { return std::move(notes_); }

 private:
  model::Model& model_;
  const model::Metamodel& metamodel_;
  Notes notes_;
  // the parts every construct shares, each given to the node binders that use it (DS-356)
  FieldBinder fields_;
  AnnotationBinder annotations_;
  ExtensionBinder extensions_{annotations_};
  TypeBinder types_;
  SignatureBinder signatures_{types_};
  FormulaBinder formulas_;
  MemberBodyBinder bodies_{fields_, annotations_};
  MemberBinder members_{types_, signatures_, bodies_};
  // the node binders, held as what they are to the binder: each binds the kinds it takes; NodeBinderFactory names
  // the concrete ones (DS-365, DS-404)
  std::vector<std::unique_ptr<INodeBinder>> binders_;
  std::optional<Dispatch> dispatch_;  // built from the grammar of the first file: a workspace is read by one grammar
};

}  // namespace bind
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_BIND_BINDER_HPP
