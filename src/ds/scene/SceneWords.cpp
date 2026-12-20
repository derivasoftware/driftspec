#include "drift/ds/scene/SceneWords.hpp"

#include <string>

namespace drift {
namespace ds {
namespace scene {

using drift::core::scene::Role;
using drift::core::scene::SceneKind;
using drift::core::scene::SceneTag;

namespace {

// a row's notation as ds writes it: the visibility always, a call's parameters by name, a return only when written
const char* const kAttribute = "{vis} {name}: {type}";
const char* const kCall = "{vis} {name}({params}){ → type}";

Role roleOf(model::Kind kind) {
  switch (kind) {
    case model::Kind::Package:
    case model::Kind::Module:
    case model::Kind::Deployment:
      return Role::Container;
    case model::Kind::Interface:
      return Role::Contract;
    case model::Kind::Enum:
      return Role::Value;
    case model::Kind::Function:
      return Role::Function;
    case model::Kind::Attribute:
    case model::Kind::Method:
    case model::Kind::Operator:
    case model::Kind::Operation:
      return Role::Member;
    default:
      return Role::Type;
  }
}

std::string notationOf(model::Kind kind) {
  switch (kind) {
    case model::Kind::Attribute:
      return kAttribute;
    case model::Kind::Method:
    case model::Kind::Operator:
      return kCall;
    case model::Kind::Operation:
      return "{name}{  ·  detail}";  // an interface's operation and its command
    default:
      return "";
  }
}

}  // namespace

std::vector<SceneKind> SceneWords::kinds(const model::Metamodel& metamodel) {
  std::vector<SceneKind> out;
  for (const auto& k : metamodel.kinds())
    out.push_back({metamodel.nameOf(k.kind), roleOf(k.kind), model::Metamodel::categoryName(k.category), notationOf(k.kind)});
  // the scene's own words: what a box says it is beyond its kind, and the rows no member of the model is
  out.push_back({"dataclass", Role::Value, "", ""});
  out.push_back({"abstract", Role::Type, "", ""});  // a class whose methods are all abstract says its own role, contract
  out.push_back({"variables", Role::Type, "", ""});
  out.push_back({"signature", Role::Member, "", "{name}({params}){ → type}"});
  out.push_back({"value", Role::Member, "", "{name}"});
  return out;
}

std::vector<SceneTag> SceneWords::tags() {
  std::vector<SceneTag> out;
  // a class's stereotypes, as the checker derives them, and a member's flags: for the styles, none in a label
  for (const char* t : {"value", "abstract", "interface", "equatable", "ordered", "hashable", "printable", "static", "const", "constructor",
                        "destructor", "many", "optional"})
    out.push_back({t, false});
  return out;
}

drift::core::scene::SceneDocument SceneWords::declared(const model::Metamodel& metamodel) {
  drift::core::scene::SceneDocument d;
  d.kinds = kinds(metamodel);
  d.tags = tags();
  return d;
}

}  // namespace scene
}  // namespace ds
}  // namespace drift
