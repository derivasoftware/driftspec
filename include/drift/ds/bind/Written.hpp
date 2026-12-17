#ifndef DRIFTSPEC_BIND_WRITTEN_HPP
#define DRIFTSPEC_BIND_WRITTEN_HPP

#include <string>

#include "drift/core/finding/Location.hpp"
#include "drift/core/rules/Formula.hpp"

namespace drift {
namespace ds {
namespace bind {

/// What a write a file's binding made was (DS-1255): each a call of the bind context, in a fragment's order.
enum class WriteKind { Declare, Relate, Report, Annotate, AddUp, Refine, State, ReferUnread, SatisfiedUnread, Reference, Message, Event };

/// A relation as a file's binding wrote it, by the relation's public fields and owned: a fragment holds nothing of
/// a model's own (DS-1284 keeps the model's names in a store of the model's).
struct WrittenRelation {
  std::string kind;
  std::string from;
  std::string to;
  drift::core::finding::Location location;
  std::string multiplicity;
  bool capture = false;
};

/// A field written on an entity: annotated, or added up (DS-989).
struct WrittenField {
  std::string id;
  std::string key;
  std::string value;
};

/// What a rule, a definition or a table states, by its identity.
struct WrittenFormula {
  std::string id;
  drift::core::rules::Formula formula;
};

}  // namespace bind
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_BIND_WRITTEN_HPP
