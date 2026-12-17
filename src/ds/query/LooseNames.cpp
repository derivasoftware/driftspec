#include "drift/ds/query/LooseNames.hpp"

#include <algorithm>
#include <cctype>
#include <set>

#include "drift/ds/model/Identity.hpp"
#include "drift/ds/model/Index.hpp"
#include "drift/ds/model/Paths.hpp"
#include "drift/ds/model/Spelling.hpp"

namespace drift {
namespace ds {
namespace query {

LooseNames::LooseNames(const model::Model& model) : model_(model) {
  for (const auto& [id, e] : model_.entities()) {
    if (e.expected) continue;
    if (e.kind == model::Kind::Class || e.kind == model::Kind::Enum || e.kind == model::Kind::Interface)
      declared_[e.name.substr(0, e.name.find('<'))].push_back(id);
    for (const std::string& written : namesIn(typesOf(e))) ++written_[lastOf(written)];
  }
}

std::string LooseNames::typesOf(const model::Entity& e) {
  if (e.kind == model::Kind::Message || e.kind == model::Kind::Class) return "";
  std::string types = e.kind == model::Kind::Attribute ? e.field("type") : e.field("returns");
  for (const model::Param& p : e.params) types += " " + p.type;
  return types;
}

std::vector<std::string> LooseNames::namesIn(const std::string& type) {
  std::vector<std::string> out;
  std::string word;
  for (std::size_t i = 0; i <= type.size(); ++i) {
    const char c = i < type.size() ? type[i] : ' ';
    if (std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_' || c == ':' || c == '@' || c == '.') {
      word += c;
    } else if (!word.empty()) {
      out.push_back(word);
      word.clear();
    }
  }
  return out;
}

bool LooseNames::capital(const std::string& name) { return std::isupper(static_cast<unsigned char>(name[0])) != 0; }

std::string LooseNames::lastOf(const std::string& name) {
  const auto at = name.find_last_of(":@.");
  return at == std::string::npos ? name : name.substr(at + 1);
}

bool LooseNames::qualifies(const std::string& written, const std::string& id) {
  const auto parts = [](const std::string& name) {
    std::set<std::string> out;
    std::string part;
    for (const char c : name + ":") {
      if (c != ':' && c != '@' && c != '.') {
        part += c;
      } else if (!part.empty()) {
        out.insert(part);
        part.clear();
      }
    }
    return out;
  };
  const std::set<std::string> own = parts(id);
  std::set<std::string> before = parts(written.substr(0, written.size() - lastOf(written).size()));
  return std::all_of(before.begin(), before.end(), [&own](const std::string& p) { return own.count(p) > 0; });
}

void LooseNames::ofType(const model::Entity& holder, const std::string& type, std::vector<Answer>& out) const {
  std::set<std::string> linked;  // the last names of what the holder's types relate
  for (const auto& r : model_.index().relationsFrom(holder.id)) {
    const std::string last = lastOf(r.to);
    linked.insert(last.substr(0, last.find('<')));
  }
  std::set<std::string> said;
  const std::vector<std::string> own = namesIn(holder.field("template"));  // its own parameters are no names of the design
  linked.insert(own.begin(), own.end());
  if (const model::Entity* box = model_.find(holder.scope))
    for (const model::Param& p : box->params) linked.insert(p.name);  // nor are those of the class around it
  for (const std::string& written : namesIn(type)) {
    const std::string last = lastOf(written);
    if (last.empty() || linked.count(last) || model_.find(written) || !said.insert(written).second) continue;
    std::vector<std::string> like;
    std::string how = " links nothing: did you mean ";
    const auto same = declared_.find(last);
    if (same != declared_.end())
      for (const std::string& id : same->second)
        if (qualifies(written, id) && id != holder.scope) like.push_back(id);  // a class may name itself
    // a short name is one letter off many others, and one written again and again is no slip
    if (same == declared_.end() && last.size() > 3 && written_.at(last) <= 3)
      for (const auto& [name, ids] : declared_)
        if (name.size() > 3 && capital(last) == capital(name) && model::Spelling::oneEditApart(last, name))
          for (const std::string& id : ids)
            if (qualifies(written, id)) like.push_back(id);
    if (like.empty()) continue;
    for (std::size_t i = 0; i < like.size(); ++i) how += (i ? " or " : "") + like[i];
    out.push_back({"name", holder.id, written + how});
  }
}

void LooseNames::ofReceiver(const model::Entity& message, std::vector<Answer>& out) const {
  const std::string receiver = message.field("to");
  if (receiver.size() < 4 || receiver == "self" || !message.field("type").empty()) return;
  const std::string holder = model::Paths(model_).holderOf(message.scope);
  std::set<std::string> names;
  for (const std::string& id : model_.index().members(holder)) {
    const model::Entity* e = model_.find(id);
    if (e && e->kind == model::Kind::Attribute) names.insert(e->name);
  }
  for (const auto& r : model_.index().relationsFromOfKind(message.scope, "behaviour-of")) {
    const model::Entity* subject = model_.find(r.to);
    if (!subject) continue;
    for (const model::Param& p : subject->params) names.insert(p.name);
  }
  if (names.count(receiver) || boundIn(message.scope).count(receiver)) return;  // a value the sequence makes is no slip
  for (const std::string& name : names)
    if (name.size() > 3 && model::Spelling::oneEditApart(receiver, name))
      out.push_back({"name", message.scope, receiver + " links nothing: did you mean " + holder + "::" + name});
}

std::set<std::string> LooseNames::boundIn(const std::string& sequence) const {
  std::set<std::string> out;
  if (const model::Entity* behaviour = model_.find(sequence))
    for (const auto& [key, value] : behaviour->fields)
      if (key.rfind("local.", 0) == 0) out.insert(key.substr(6));  // local stock: Stock
  for (const std::string& id : model_.index().members(sequence))
    if (const model::Entity* step = model_.find(id)) {
      const std::string result = step->field("result");  // -> make() -> stocks
      if (!result.empty()) out.insert(result);
    }
  return out;
}

std::vector<Answer> LooseNames::all() const {
  std::vector<Answer> out;
  for (const auto& [id, e] : model_.entities()) {
    if (e.expected) continue;
    const std::string types = typesOf(e);
    if (!types.empty()) ofType(e, types, out);
    if (e.kind == model::Kind::Message) ofReceiver(e, out);
  }
  return out;
}

}  // namespace query
}  // namespace ds
}  // namespace drift
