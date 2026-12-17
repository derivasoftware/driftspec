#include "drift/ds/check/Resolver.hpp"

#include <algorithm>
#include <set>
#include <string_view>
#include <vector>

#include "drift/ds/bind/TypeTokens.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace drift {
namespace ds {
namespace check {

// a scope's levels are its text read outward, so they are computed once per scope; what each level finds is asked of
// the model every time (DS-733)
const std::vector<std::string>& Resolver::levelsOf(const std::string& scope) const {
  const auto kept = levels_.find(scope);
  if (kept != levels_.end()) return kept->second;
  std::vector<std::string> levels;
  for (std::string s = scope; !s.empty(); s = model::Scope(s).outer().text()) levels.push_back(s);
  return levels_.emplace(scope, std::move(levels)).first->second;
}

bool Resolver::keepsQualified(const std::string& level, const std::string& name) const {
  // as Scope::qualify writes it: after a package's @ the name follows at once, else after ::
  candidate_.assign(level);
  if (level.back() != '@') candidate_.append("::");
  candidate_.append(name);
  return model_.find(candidate_) != nullptr;
}

std::string Resolver::resolve(const std::string& name, const std::string& scope) const {
  return resolve(name, scope, model::NameForm::of(name));
}

std::string Resolver::resolve(const std::string& name, const std::string& scope, const model::NameForm& form) const {
  // a bare name is looked for from the innermost scope outward first: a class Cart beside its user wins over
  // a root package named Cart (DS-224); a qualified name, an artefact or a root package is found as written
  const bool walkedFirst = !form.qualified && !form.artefact;
  if (walkedFirst) {
    for (const std::string& s : levelsOf(scope))
      if (keepsQualified(s, name) && candidate_ != name) return candidate_;
  }
  if (model_.find(name)) return name;  // a full id (pkg@mod::Class), a global artefact, a package
  if (form.stem < name.size()) {       // an artefact written with its revision: its stem, read in place (DS-734)
    const std::string_view bare(name.data(), form.stem);
    if (model_.find(bare)) return std::string(bare);
  }
  if (form.absolute) return model_.index().throughCapture(name);  // absolute: a path through a capture, or nothing (DS-950)
  // a bare name was walked already, every candidate but the name itself, which was tried just above: walked again it
  // finds nothing, so only a qualified name or an artefact walks here (DS-506)
  if (!walkedFirst) {
    for (const std::string& s : levelsOf(scope))
      if (keepsQualified(s, name)) return candidate_;
  }
  // a bare name that no scope on the way declares: the class of that name in the same package, as the code
  // imports it from a sibling module (`Plan` written in cli for plan::Plan). Two classes of the name: none,
  // and the linker says so (DS-325). The same rule argos applies to the code (DS-18)
  if (walkedFirst) return inPackage(name, scope);
  return "";
}

std::string Resolver::inPackage(const std::string& name, const std::string& scope) const {
  const std::vector<std::string> found = namesakes(name, scope);
  return found.size() == 1 ? found.front() : "";  // two of the name in the package: it relates nothing
}

// a bare name that resolves nowhere because two classes of its package share it: an incoherence, said (DS-325)
std::vector<std::string> Resolver::ambiguous(const std::string& name, const std::string& scope) const {
  return ambiguous(name, scope, resolve(name, scope));
}

std::vector<std::string> Resolver::ambiguous(const std::string& name, const std::string& scope, const std::string& resolved) const {
  return ambiguous(name, scope, resolved, model::NameForm::of(name));
}

std::vector<std::string> Resolver::ambiguous(const std::string& name, const std::string& scope, const std::string& resolved,
                                             const model::NameForm& form) const {
  if (form.artefact || !resolved.empty()) return {};
  if (form.absolute) {  // a path through two captures of one name (DS-950): the entities it reaches
    std::vector<std::string> found = model_.index().throughCaptures(name);
    if (found.size() < 2) found.clear();
    return found;
  }
  if (form.qualified) {  // an operation named bare, two of that name in its owner (DS-455)
    const std::string owner = resolve(model::Identity(name).scope().text(), scope);
    std::vector<std::string> found = owner.empty() ? std::vector<std::string>{} : overloadsOf(owner, model::Identity(name).lastName());
    if (found.size() < 2) found.clear();
    return found;
  }
  std::vector<std::string> found = namesakes(name, scope);
  if (found.size() < 2) found.clear();
  return found;
}

std::vector<std::string> Resolver::namesakes(const std::string& name, const std::string& scope) const {
  const std::string_view package = model::Scope::packageOf(scope);  // read in place (DS-1229)
  if (package.empty()) return {};                                   // written from the top package: no package to ask
  const auto open = name.find('<');
  const std::string_view arity = open == std::string::npos ? std::string_view() : std::string_view(name).substr(open);
  // the package and the simple name written into the resolver's buffers, which keep their room between calls
  package_.assign(package);
  simple_.assign(name, 0, open);
  // the model keeps the declared classes and enums by package and name: the arity is told on that short list
  std::vector<std::string> found;
  for (const std::string& id : model_.index().named(package_, simple_)) {
    const bool templated = !id.empty() && id.back() == '>';
    if (arity.empty() ? templated : id.size() < arity.size() || id.compare(id.size() - arity.size(), arity.size(), arity) != 0) continue;
    found.push_back(id);
  }
  return found;
}

bool Resolver::derives(const std::string& derived, const std::string& base) const {
  std::vector<std::string> pending{derived};
  std::set<std::string> seen;
  while (!pending.empty()) {
    const std::string current = pending.back();
    pending.pop_back();
    if (current == base) return true;
    if (!seen.insert(current).second) continue;
    for (const auto& r : model_.index().relationsFromOfKind(current, "inherits")) {
      pending.push_back(r.to);
    }
  }
  return false;
}

// a member is found where it is declared, the type first and then its bases, nearest first (DS-105)
const model::Entity* Resolver::member(const std::string& type, const std::string& name, int argc) const {
  std::vector<std::string> level{type};
  std::set<std::string> seen;
  while (!level.empty()) {
    std::vector<std::string> next;
    for (const auto& t : level) {
      if (!seen.insert(t).second) continue;
      member_.assign(t).append("::").append(name);  // one buffer for every level's candidate (DS-1229)
      if (const model::Entity* m = model_.find(member_)) return m;
      for (const auto& r : model_.index().relationsFromOfKind(t, "inherits")) next.push_back(r.to);
    }
    level.swap(next);
  }
  const std::vector<std::string> overloads = overloadsOf(type, name, argc);  // the one it could be a call of (DS-455)
  return overloads.size() == 1 ? model_.find(overloads.front()) : nullptr;
}

std::vector<std::string> Resolver::overloadsOf(const std::string& type, const std::string& name, int argc) const {
  std::vector<std::string> level{type};
  std::set<std::string> seen;
  while (!level.empty()) {
    std::vector<std::string> next, found;
    for (const auto& t : level) {
      if (!seen.insert(t).second) continue;
      member_.assign(t).append("::").append(name);  // the bare identity an overload of the level has (DS-1229)
      for (const auto& id : model_.index().members(t)) {
        if (id.size() <= member_.size() || id.back() != ')' || model::Identity(id).bare().text() != member_) continue;
        const model::Entity* m = model_.find(id);
        if (m && (argc < 0 || m->takes(argc))) found.push_back(id);
      }
      for (const auto& r : model_.index().relationsFromOfKind(t, "inherits")) next.push_back(r.to);
    }
    if (!found.empty()) return found;  // the nearest that has any, as a member is found
    level.swap(next);
  }
  return {};
}

std::vector<std::string> Resolver::functionOverloads(const std::string& name, const std::string& scope, int argc,
                                                     std::string* owner) const {
  // f(int) and f(int, int) carry their types in their identity, so the bare name finds neither: the call is told
  // by its arguments, as a method's is (DS-455), from the innermost scope outward
  for (std::string s = scope;; s = model::Scope(s).outer().text()) {
    const model::Identity candidate = model::Scope(s).qualify(name);
    const std::string type = candidate.scope().text();
    std::vector<std::string> any;
    for (const auto& id : overloadsOf(type, candidate.lastName())) {
      const model::Entity* e = model_.find(id);
      if (e && e->kind == model::Kind::Function) any.push_back(id);
    }
    if (!any.empty()) {
      *owner = type;
      std::vector<std::string> found;
      for (const auto& id : any) {
        if (argc < 0 || model_.find(id)->takes(argc)) found.push_back(id);
      }
      return found;
    }
    if (s.empty()) return {};
  }
}

std::string Resolver::privateOnTheWay(const std::string& from, const std::string& target) const {
  // every scope out of `from` is a start of it: the chain is their lengths, cut in place, no scope built (DS-1232)
  // the chain and the walk in the resolver's buffers, which keep their room between calls (DS-1229)
  std::vector<std::size_t>& chain = chain_;
  chain.clear();
  for (walk_.assign(from); !walk_.empty(); walk_.resize(model::Scope::outerLength(walk_))) chain.push_back(walk_.size());
  const auto inChain = [&](std::string_view scope) {
    return std::find(chain.begin(), chain.end(), scope.size()) != chain.end() && from.compare(0, scope.size(), scope) == 0;
  };
  // down from the first container they share: a child is seen from inside its parent, so siblings see each other
  std::string& t = walk_;
  for (t.assign(target); !t.empty() && !inChain(t);) {
    const model::Entity* e = model_.find(t);
    if (!e) return "";
    const auto visibility = e->fields.find("visibility");
    const std::size_t parentLength = model::Scope::outerLength(t);
    const std::string_view parent = std::string_view(t).substr(0, parentLength);
    if (visibility != e->fields.end() && visibility->second == "-" && !inChain(parent)) return t;
    // protected: seen from inside its class and from a class that derives from it (DS-224)
    if (visibility != e->fields.end() && visibility->second == "#" && !inChain(parent)) {
      const std::string base(parent);
      bool derived = false;
      for (const std::size_t length : chain) {
        const std::string s = from.substr(0, length);
        derived = derived || (model_.find(s) && model_.find(s)->kind == model::Kind::Class && derives(s, base));
      }
      if (!derived) return t;
    }
    t.resize(parentLength);
  }
  return "";
}

// the element of a type is the one entity of the design its text names; none, or two or more, and the type
// has no element: calls through it are not typed, and nothing is said (DS-18)
std::string Resolver::resolveTypeText(const std::string& text, const std::string& scope) const {
  std::set<std::string> designed;
  for (const bind::TypeToken& token : bind::TypeToken::scan(text)) {
    const std::string name = token.args.empty() ? token.name : model::Identity(token.name).withArity(token.args.size()).text();
    const std::string id = resolve(name, scope);
    const model::Entity* e = id.empty() ? nullptr : model_.find(id);
    if (e && !e->expected) designed.insert(id);
  }
  return designed.size() == 1 ? *designed.begin() : "";
}

}  // namespace check
}  // namespace ds
}  // namespace drift
