#ifndef DRIFTSPEC_BIND_WRITTEN_HPP
#define DRIFTSPEC_BIND_WRITTEN_HPP

#include <string>
#include <utility>
#include <vector>

#include "drift/core/finding/Location.hpp"
#include "drift/core/rules/Formula.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/model/Names.hpp"

namespace drift {
namespace ds {
namespace bind {

/// What a write a file's binding made was (DS-1255): each a call of the bind context, in a fragment's order.
enum class WriteKind {
  Declare,
  Relate,
  Report,
  Annotate,
  AddUp,
  Place,
  Refine,
  State,
  ReferUnread,
  SatisfiedUnread,
  Reference,
  Message,
  Event,
  Style
};

/// A name a fragment holds: its id in the run's name store (DS-1322), which keeps its text once and never moves it.
/// What repeats from file to file and version to version is held so (identities, names, scopes, paths, keys); what is
/// reworded from version to version (a field's value, a finding's message) is kept as text, not added to the store.
using Name = model::Names::Id;

/// Where something is written, its file a name.
struct WrittenPlace {
  Name file = model::Names::kNone;
  int line = 0;
  int column = 0;
  int endLine = 0;
  int endColumn = 0;
};

/// A parameter as written: its name and type names, its default as text.
struct WrittenParam {
  Name name = model::Names::kNone;
  Name type = model::Names::kNone;
  std::string defaultValue;
};

/// A field's place as written (model::FieldPlace): its key and its files names.
struct WrittenFieldPlace {
  Name key = model::Names::kNone;
  WrittenPlace location;
  WrittenPlace value;
};

/// An entity as a file's binding declared or refined it: its names held, its field values and the few transitions
/// and rules a state machine writes as they are.
struct WrittenEntity {
  model::Kind kind = model::Kind::Package;
  Name id = model::Names::kNone;
  Name name = model::Names::kNone;
  Name scope = model::Names::kNone;
  std::vector<std::pair<Name, std::string>> fields;  ///< by key, in the entity's order
  std::vector<WrittenFieldPlace> written;            ///< where each is written
  std::vector<Name> flags;
  std::vector<WrittenParam> params;
  std::vector<Name> args;
  std::vector<model::WrittenTransition> transitions;
  std::vector<model::WrittenRule> rules;
  WrittenPlace location;
  bool expected = false;
};

/// A relation as written, by its public fields: a fragment holds nothing of a model's own.
struct WrittenRelation {
  Name kind = model::Names::kNone;
  Name from = model::Names::kNone;
  Name to = model::Names::kNone;
  WrittenPlace location;
  Name multiplicity = model::Names::kNone;
  bool capture = false;
};

/// A field written on an entity: annotated, or added up (DS-989).
struct WrittenField {
  Name id = model::Names::kNone;
  Name key = model::Names::kNone;
  std::string value;
};

/// Where fields read after their entity is declared are written.
struct WrittenPlaces {
  Name id = model::Names::kNone;
  std::vector<WrittenFieldPlace> places;
};

/// What a rule, a definition or a table states, by its identity.
struct WrittenFormula {
  std::string id;
  drift::core::rules::Formula formula;
};

/// A name written, for the checker to resolve (bind::Reference), its names held.
struct WrittenReference {
  Name from = model::Names::kNone;
  Name target = model::Names::kNone;
  Name scope = model::Names::kNone;
  Name relation = model::Names::kNone;
  model::Kind expectedKind = model::Kind::Package;
  WrittenPlace location;
  Name multiplicity = model::Names::kNone;
  std::vector<Name> args;
  bool soft = false;
  bool reversed = false;
};

/// A message of a behaviour (bind::Message), its names held.
struct WrittenMessage {
  Name sequence = model::Names::kNone;
  Name message = model::Names::kNone;
  Name to = model::Names::kNone;
  Name op = model::Names::kNone;
  int argc = 0;
  WrittenPlace location;
  bool returns = false;
};

/// An event or an action of a state machine (bind::Event), its names held.
/// A style block as written (DS-1336): where it is, and its text.
struct WrittenStyle {
  WrittenPlace location;
  std::string text;
};

struct WrittenEvent {
  Name state = model::Names::kNone;
  Name entity = model::Names::kNone;
  Name scope = model::Names::kNone;
  Name event = model::Names::kNone;
  bool action = false;
  WrittenPlace location;
};

}  // namespace bind
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_BIND_WRITTEN_HPP
