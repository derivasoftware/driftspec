#include "drift/ds/model/RelationChains.hpp"

namespace drift {
namespace ds {
namespace model {

void RelationChains::link(std::uint32_t key, std::uint32_t position) {
  if (key >= head_.size()) {
    head_.resize(key + 1, kEnd);
    tail_.resize(key + 1, kEnd);
  }
  if (position >= next_.size()) next_.resize(position + 1, kEnd);
  next_[position] = kEnd;
  if (head_[key] == kEnd)
    head_[key] = position;
  else
    next_[tail_[key]] = position;
  tail_[key] = position;
}

void RelationChains::clear() {
  head_.clear();
  tail_.clear();
  next_.clear();
}

}  // namespace model
}  // namespace ds
}  // namespace drift
