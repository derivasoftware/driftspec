#include "drift/ds/model/Names.hpp"

#include <cstring>
#include <stdexcept>

namespace drift {
namespace ds {
namespace model {

Names::Names() : slots_(64, 0), owner_(std::this_thread::get_id()) {}

std::uint32_t Names::hash(std::string_view text) {
  // a word at a time, the length mixed in: ids are long and share their prefixes. An id is given in the order the
  // names arrive, never by this hash, so what ds writes does not depend on it
  constexpr std::uint64_t kOdd = 0x9E3779B97F4A7C15ull;
  std::uint64_t h = kOdd ^ text.size();
  const char* p = text.data();
  std::size_t n = text.size();
  for (; n >= 8; n -= 8, p += 8) {
    std::uint64_t w;
    std::memcpy(&w, p, 8);
    h = (h ^ w) * kOdd;
    h ^= h >> 29;
  }
  std::uint64_t tail = 0;
  if (n) std::memcpy(&tail, p, n);
  h = (h ^ tail ^ (std::uint64_t{n} << 56)) * kOdd;
  h ^= h >> 33;
  h *= 0xFF51AFD7ED558CCDull;
  h ^= h >> 33;
  return static_cast<std::uint32_t>(h ^ (h >> 32));
}

std::size_t Names::slotOf(std::string_view text, std::uint32_t h) const {
  const std::size_t mask = slots_.size() - 1;
  for (std::size_t at = h & mask;; at = (at + 1) & mask) {
    const std::uint32_t held = slots_[at];
    if (held == 0) return at;
    if (hashes_[held - 1] == h && texts_[held - 1] == text) return at;
  }
}

void Names::grow() {
  std::vector<std::uint32_t> slots(slots_.size() * 2, 0);
  const std::size_t mask = slots.size() - 1;
  for (std::uint32_t id = 0; id < texts_.size(); ++id) {
    std::size_t at = hashes_[id] & mask;
    while (slots[at] != 0) at = (at + 1) & mask;
    slots[at] = id + 1;
  }
  slots_.swap(slots);
}

void Names::owned() const {
#ifndef NDEBUG
  // a defect of ds, not of the specification read: the store is single-threaded by contract (CST-00732-1)
  if (std::this_thread::get_id() != owner_) throw std::logic_error("the names of a model asked from another thread than its own");
#endif
}

Names::Id Names::intern(std::string_view text) {
  owned();
  const std::uint32_t h = hash(text);
  const std::uint32_t found = slots_[slotOf(text, h)];
  if (found != 0) return found - 1;
  if (texts_.size() >= kNone - 1) throw std::length_error("more names than a model's store can number");
  // the text where it will stay; `text` is copied before anything moves, as it may be a view of one this store holds
  char* at = nullptr;
  if (text.size() > kBlock / 4) {  // a long name a block of its own, so the shared block is not left mostly empty
    large_.emplace_back(new char[text.size()]);
    at = large_.back().get();
  } else {
    if (blocks_.empty() || room_ - used_ < text.size()) {  // none yet, the empty name included, or no room
      blocks_.emplace_back(new char[kBlock]);
      used_ = 0;
      room_ = kBlock;
    }
    at = blocks_.back().get() + used_;
    used_ += text.size();
  }
  if (!text.empty()) std::memcpy(at, text.data(), text.size());
  const std::string_view kept(at, text.size());
  const Id id = static_cast<Id>(texts_.size());
  texts_.push_back(kept);
  hashes_.push_back(h);
  bytes_ += text.size();
  if ((texts_.size() + 1) * 4 > slots_.size() * 3) grow();  // placed below after growing, so its slot is current
  slots_[slotOf(kept, h)] = id + 1;
  return id;
}

Names::Id Names::find(std::string_view text) const {
  owned();
  const std::uint32_t found = slots_[slotOf(text, hash(text))];
  return found == 0 ? kNone : found - 1;
}

std::string_view Names::text(Id id) const {
  owned();
  return texts_[id];
}

}  // namespace model
}  // namespace ds
}  // namespace drift
