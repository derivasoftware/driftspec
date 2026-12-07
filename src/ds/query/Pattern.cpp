#include "drift/ds/query/Pattern.hpp"

#include <utility>

namespace drift {
namespace ds {
namespace query {

// what the pattern is written as, read once: a prefix keeps what comes before its *, and the module a trailing ::
// names; a name the model declares as a module keeps the module with its ::
Pattern::Pattern(const model::Model& model, std::string text) : text_(std::move(text)) {
  if (!text_.empty() && text_.back() == '*') {
    prefix_ = true;
    start_ = text_.substr(0, text_.size() - 1);
    if (start_.size() > 2 && start_.compare(start_.size() - 2, 2, "::") == 0) whole_ = start_.substr(0, start_.size() - 2);
    return;
  }
  const model::Entity* named = model.find(text_);
  if (named && named->kind == model::Kind::Module) {
    module_ = true;
    start_ = text_ + "::";
  }
}

bool Pattern::takes(const model::Entity& entity) const {
  if (entity.id == text_) return true;  // its identity
  // a prefix, over the identity or the scope; one ending in :: takes what is written in the module before it
  if (prefix_) return entity.id.rfind(start_, 0) == 0 || entity.scope.rfind(start_, 0) == 0 || (!whole_.empty() && entity.scope == whole_);
  // a module, what it holds at any depth
  if (module_) return entity.scope == text_ || entity.scope.rfind(start_, 0) == 0;
  // a template written without its arity
  const auto lt = entity.id.find('<');
  return lt == text_.size() && entity.id.compare(0, lt, text_) == 0;
}

std::vector<const model::Entity*> Pattern::candidates(const model::Model& model) const {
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
  if (prefix_) {
    byId(start_);
    add(model.index().scopedUnder(start_));
    if (!whole_.empty()) add(model.index().members(whole_));  // what the module before a trailing :: declares itself
  } else if (module_) {
    if (const model::Entity* e = model.find(text_)) out.push_back(e);  // the module itself
    byId(start_);                                                      // what is named inside it
    add(model.index().members(text_));                                 // what it declares
    add(model.index().scopedUnder(start_));                            // and what that holds, at any depth: p@m1 is no scope of p@m10
  } else {
    byId(text_);  // its identity, or a template's with its arity
  }
  return out;
}

}  // namespace query
}  // namespace ds
}  // namespace drift
