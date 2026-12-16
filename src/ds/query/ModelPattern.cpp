#include "drift/ds/query/ModelPattern.hpp"

#include <utility>

namespace drift {
namespace ds {
namespace query {

// a name the model declares as a module is a container: the pattern takes what it holds at any depth
ModelPattern::ModelPattern(const model::Model& model, std::string text)
    : pattern_(
          text,
          [&model, &text] {
            const model::Entity* named = model.find(text);
            return named && named->kind == model::Kind::Module;
          }(),
          drift::core::query::Naming{"::", '<'}) {}

std::vector<const model::Entity*> ModelPattern::candidates(const model::Model& model) const {
  std::vector<const model::Entity*> out;
  // an identity starting with `start`: the model keeps its entities sorted by identity
  const auto byId = [&model, &out](const std::string& start) {
    for (auto it = model.entities().lower_bound(start); it != model.entities().end() && it->first.rfind(start, 0) == 0; ++it)
      out.push_back(&it->second);
  };
  // a scope starting with `start`, or that scope itself: an artefact's identity does not start with its scope (REQ-1
  // in p@m)
  const auto add = [&model, &out](const std::vector<std::string>& ids) {
    for (const std::string& id : ids)
      if (const model::Entity* e = model.find(id)) out.push_back(e);
  };
  if (pattern_.prefix()) {
    byId(pattern_.start());
    add(model.index().scopedUnder(pattern_.start()));
    if (!pattern_.whole().empty()) add(model.index().members(pattern_.whole()));  // what the module before a trailing :: declares itself
  } else if (pattern_.container()) {
    if (const model::Entity* e = model.find(pattern_.text())) out.push_back(e);  // the module itself
    byId(pattern_.start());                                                      // what is named inside it
    add(model.index().members(pattern_.text()));                                 // what it declares
    add(model.index().scopedUnder(pattern_.start()));  // and what that holds, at any depth: p@m1 is no scope of p@m10
  } else {
    byId(pattern_.text());  // its identity, or a template's with its arity
  }
  return out;
}

}  // namespace query
}  // namespace ds
}  // namespace drift
