#include "drift/ds/machine/Senders.hpp"

#include <memory>
#include <set>

#include "drift/ds/model/Paths.hpp"

namespace drift {
namespace ds {
namespace machine {

Senders::Senders(const model::Model& model) {
  std::map<std::string, std::size_t> order;  // each behaviour's place in the model, so each list keeps it
  std::vector<const model::Entity*> sequences;
  for (const auto& pair : model.entities()) {
    if (pair.second.kind != model::Kind::Sequence) continue;
    order[pair.first] = sequences.size();
    sequences.push_back(&pair.second);
  }
  const model::Paths paths(model);
  std::map<std::string, std::set<std::size_t>> sending;
  for (const auto& pair : model.entities()) {
    const model::Entity& m = pair.second;
    if (m.kind != model::Kind::Message || m.field("return") == "true" || m.field("op").empty()) continue;
    for (const std::string& holder : model.index().holders(m.id)) {  // the behaviour it is written in: the nearest
      const auto at = order.find(holder);
      if (at == order.end()) continue;
      sending[m.field("to") == "self" ? paths.holderOf(holder) : m.field("type")].insert(at->second);
      break;
    }
  }
  for (const auto& pair : sending)
    for (std::size_t i : pair.second) bySubject_[pair.first].push_back(sequences[i]);
}

const Senders& Senders::over(const model::Model& model) {
  static const std::string kKey = "machine::Senders";
  auto kept = std::static_pointer_cast<const Senders>(model.derived(kKey));
  if (!kept) {
    kept = std::make_shared<const Senders>(model);
    model.keep(kKey, kept);
  }
  return *kept;  // the model keeps it until it changes, and a change is no question a reader asks while it reads
}

const std::vector<const model::Entity*>& Senders::of(const std::string& subject) const {
  static const std::vector<const model::Entity*> none;
  const auto found = bySubject_.find(subject);
  return found == bySubject_.end() ? none : found->second;
}

}  // namespace machine
}  // namespace ds
}  // namespace drift
