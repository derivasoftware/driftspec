#include "drift/ds/scene/SceneWords.hpp"

#include <string>

namespace drift {
namespace ds {
namespace scene {

using drift::core::scene::Role;
using drift::core::scene::SceneKind;
using drift::core::scene::SceneTag;

Role SceneWords::roleOf(model::Kind kind) {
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

std::string SceneWords::notationOf(model::Kind kind) {
  switch (kind) {  // a row as ds writes it: the visibility always, a call's parameters by name, a return only when written
    case model::Kind::Attribute:
      return "{vis} {name}: {type}";
    case model::Kind::Method:
    case model::Kind::Operator:
      return "{vis} {name}({params}){ → type}";
    case model::Kind::Operation:
      return "{name}{  ·  detail}";  // an interface's operation and its command
    default:
      return "";
  }
}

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

const std::string& SceneWords::style() {
  // the look of ds's own words, in the core's rule language; a word left out takes its role's (the core's layer)
  static const std::string text =
      "kind class: letter C, chip CLS, accent hue-1\n"
      "kind interface: letter I, chip INT, accent hue-2\n"
      "kind dataclass: letter D, chip DAT, accent hue-3\n"
      "kind enum: letter E, chip ENM, accent hue-4\n"
      "kind function: letter F, chip FN, accent hue-5\n"
      "kind abstract: letter A, chip ABS, accent hue-6, italic\n";
  return text;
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
