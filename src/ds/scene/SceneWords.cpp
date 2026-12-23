#include "drift/ds/scene/SceneWords.hpp"

#include <map>
#include <string>

#include "drift/ds/theme/DrawingPalette.hpp"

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
  // the look of the words ds's scene adds, in the core's rule language; the domain's kinds take theirs from its drawn
  // blocks (SceneLooks, DS-1353), and a word no layer of the tool names takes its role's (the core's layer)
  static const std::string text =
      "kind dataclass: letter D, chip DAT, accent hue-3\n"
      "kind abstract: letter A, chip ABS, accent hue-6, italic\n";
  return text;
}

drift::core::scene::SceneView SceneWords::view() {
  using drift::core::scene::Draws;
  using drift::core::scene::ListFilter;
  using drift::core::scene::ListKeep;
  using drift::core::scene::ListOf;
  const std::vector<ListFilter> filters = {
      {"all"}, {"unverified", ListKeep::Unproved}, {"unlinked", ListKeep::Unlinked}, {"draft", ListKeep::Draft}};
  const std::map<std::string, std::string> own = theme::DrawingPalette::panels();
  drift::core::scene::SceneView v;
  v.tool = "DriftSpec";
  v.perspectives = {
      {"structure", "structure", "what there is: the boxes, what they hold, what derives from what"},
      {"behaviour", "behaviour", "what happens: who calls whom, and the behaviours to replay", Draws::Calls, "tours"},
      {"logic", "logic", "what holds: the rules, where they live and what breaks them; the requirements", Draws::Rules, "req"}};
  v.buttons = {{"tours", "tours", "replay the behaviour over the structure", Draws::Boxes, "tours"},
               {"reqs", "requirements", "every requirement and constraint, what answers to it and what proves it", Draws::Boxes, "req"}};
  v.panels = {{"uc", "use cases", own.at("uc"), ListOf::Contracts, {"usecase"}, "", "", "", filters, false, true, "hue-2"},
              {"req", "requirements", "ok", ListOf::Artefacts, {"requirement"}, "", "", "", filters, false, true, "req"},
              {"ver", "verifications", own.at("ver"), ListOf::Proofs, {"verification"}, "", "", "", filters, false, true, "r-uses"},
              {"cst", "constraints", "warn", ListOf::Artefacts, {"constraint"}, "", "", "", filters, false, true, "warn"},
              {"dia", "diagrams", own.at("dia"), ListOf::Diagrams, {}, "", "", "", filters},
              {"tours", "tours", "accent", ListOf::Tours, {}, "", "", "", filters, false, true, "fg"},
              {"conv", "conversation", "agent", ListOf::Conversation, {}, "", "", "", {}, false, false},
              {"rules", "rules", own.at("rules"), ListOf::Rules, {}, "", "", "", {}, false, false},
              {"find", "findings", "warn", ListOf::Findings, {}, "", "", "", {}, false, false},
              {"cov", "coverage", "ok", ListOf::Coverage, {}, "", "", "", {}, false, false}};
  v.card = {{"ports", "ports", "hue-2", ListOf::Ports},
            {"contents", "contents", "hue-1", ListOf::Contents},
            {"relations", "relations", "r-agg", ListOf::Relations},
            {"reqs", "reqs", "req", ListOf::Artefacts},
            {"rules", "rules", "hue-6", ListOf::Rules},
            {"tours", "tours", "r-calls", ListOf::Tours},
            {"diagrams", "diagrams", "r-uses", ListOf::Diagrams}};
  v.counts = {{"static", "STATIC", "hue-1", ListOf::Contents},
              {"dynamic", "DYNAMIC", "r-calls", ListOf::Tours, {}, "", "", "tours"},
              {"logic", "LOGIC", "hue-6", ListOf::Rules, {"rule"}, "", "", "rules"},
              {"req", "REQ", "req", ListOf::Artefacts, {}, "", "", "req"},
              {"ver", "VER", "r-uses", ListOf::Proofs, {}, "", "", "ver"},
              {"uc", "UC", "hue-2", ListOf::Contracts, {"usecase"}, "", "", "uc"},
              {"rules", "RULES", "ok", ListOf::Rules, {"rule"}, "", "", "rules"}};
  v.large = 3;
  v.links = true;
  v.relations = {"inherits", "realises", "depends", "owns", "shares", "refs", "uses", "calls", "consumes", "breaks"};
  v.words = {{"answered by", "Answered by"},
             {"binds", "Use cases it binds"},
             {"bound by", "Bound by"},
             {"box", "class"},
             {"boxes", "classes"},
             {"constraint item", "req"},
             {"interface tours", "interfaces"},
             {"linked here", "req"},
             {"method tours", "methods and functions"},
             {"no proof", "no verification proves it"},
             {"not bound", "no requirement binds it"},
             {"not linked", "nothing in the design links it"},
             {"not proved", "not verified"},
             {"not realised", "nothing realises it"},
             {"not realised by any", "no interface operation realises it"},
             {"outcomes", "Outcomes, from each interface"},
             {"proof", "verification"},
             {"proofs", "verifications"},
             {"proved by", "Verified by"},
             {"proved by column", "verified by"},
             {"proves", "Proves"},
             {"refined by", "Refined by"},
             {"refines", "Refines"},
             {"reqs chip", "REQ"},
             {"requirement item", "req"},
             {"row", "member"},
             {"rows", "members"},
             {"rules chip", "RULE"},
             {"specialised by", "Specialised by"},
             {"specialises", "Specialises"},
             {"usecase", "use case"},
             {"usecase item", "use case"},
             {"verification item", "ver"}};
  return v;
}

drift::core::scene::SceneDocument SceneWords::declared(const model::Metamodel& metamodel) {
  drift::core::scene::SceneDocument d;
  d.kinds = kinds(metamodel);
  d.tags = tags();
  d.view = view();
  return d;
}

}  // namespace scene
}  // namespace ds
}  // namespace drift
