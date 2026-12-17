#include "drift/ds/bind/Fragments.hpp"

#include <utility>

namespace drift {
namespace ds {
namespace bind {

void Fragments::begin(const model::Specs& specs) {
  // every file's artefacts are named by them: a fragment made under others would name them as they were
  if (specs.names() != names_ || specs.folders() != folders_ || specs.written() != written_) {
    held_.clear();
    names_ = specs.names();
    folders_ = specs.folders();
    written_ = specs.written();
  }
  next_.clear();
  nextSpecOf_.clear();
  replayed_ = 0;
  bound_ = 0;
}

std::optional<Fragment> Fragments::take(const std::string& path, const std::string& spec) {
  const auto held = held_.find(path);
  if (held == held_.end()) return std::nullopt;
  if (specOf_[path] != spec) return std::nullopt;  // the file read in another spec names its artefacts otherwise
  std::optional<Fragment> taken(std::move(held->second));
  held_.erase(held);
  return taken;
}

void Fragments::keep(const std::string& path, const std::string& spec, Fragment fragment, bool replayed) {
  ++(replayed ? replayed_ : bound_);
  nextSpecOf_[path] = spec;
  next_.insert_or_assign(path, std::move(fragment));
}

void Fragments::end() {
  held_ = std::move(next_);
  next_.clear();
  specOf_ = std::move(nextSpecOf_);
  nextSpecOf_.clear();
}

}  // namespace bind
}  // namespace ds
}  // namespace drift
