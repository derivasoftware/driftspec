#include "drift/ds/check/Context.hpp"

#include <algorithm>
#include <utility>

#include "drift/ds/model/Metamodel.hpp"

namespace drift {
namespace ds {
namespace check {

std::string Context::current(const std::string& id) const {
  for (const auto& r : renamed_) {
    if (id == r.first) return r.second;
    if (model::Identity(id).within(model::Identity(r.first))) return r.second + id.substr(r.first.size());
  }
  return id;
}

void Context::checkVisibility(const std::string& from, const std::string& target, const drift::core::finding::Location& location) {
  const std::string hidden = resolver_.privateOnTheWay(from, target);
  if (hidden.empty()) return;
  const model::Entity* h = model_.find(hidden);
  const std::string what = h && h->field("visibility") == "#" ? "protected" : "private";
  report(metamodel_.finding(
      model::Code::W_NOT_VISIBLE,
      from + " reaches " + target + (hidden == target ? ", which is " + what : " through " + hidden + ", which is " + what), location,
      from));
}

void Context::checkLeak(const std::string& from, const std::string& target, const drift::core::finding::Location& location) {
  const model::Entity* type = model_.find(target);
  const model::Entity* member = model_.find(from);
  if (!type || !member || type->expected) return;
  if (member->kind != model::Kind::Method && member->kind != model::Kind::Attribute && member->kind != model::Kind::Function &&
      member->kind != model::Kind::Operation && member->kind != model::Kind::Operator) {  // an operator has a signature too (DS-117)
    return;
  }
  const auto hidden = type->fields.find("visibility");
  if (hidden == type->fields.end() || hidden->second != "-") return;
  // the member shows the type to whoever can see the member: from outside the type's parent, if all is public on the way
  const std::string parent = model::Scope(target).outer().text();
  for (std::string s = from; s != parent; s = model::Scope(s).outer().text()) {
    if (s.empty()) return;  // the member lives elsewhere: that is W-NOT-VISIBLE's
    const model::Entity* e = model_.find(s);
    if (!e) return;
    const auto visibility = e->fields.find("visibility");
    if (visibility != e->fields.end() && visibility->second == "-") return;
  }
  report(metamodel_.finding(model::Code::W_PRIVATE_LEAK, from + " is public and shows " + target + ", which is private", location, from),
         {target});  // the private member it shows (DS-1121)
}

std::vector<drift::core::finding::Finding> Context::take() {
  std::vector<drift::core::finding::Finding> out;
  out.swap(found_);
  return out;
}

void Context::report(drift::core::finding::Finding finding, const std::vector<std::string>& reads) {
  found_.push_back(bound(std::move(finding), reads));
}

drift::core::finding::Finding Context::declared(drift::core::finding::Finding finding) const {
  std::vector<std::string> reads;
  reads.swap(finding.bound);
  return bound(std::move(finding), reads);
}

drift::core::finding::Finding Context::bound(drift::core::finding::Finding finding, const std::vector<std::string>& reads) const {
  for (const std::string& id : reads) {
    if (id == finding.subject || std::find(finding.bound.begin(), finding.bound.end(), id) != finding.bound.end()) continue;
    const model::Entity* e = model_.find(id);
    if (e != nullptr && !e->expected) finding.bound.push_back(id);
  }
  return finding;
}

}  // namespace check
}  // namespace ds
}  // namespace drift
