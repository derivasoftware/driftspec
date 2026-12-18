#ifndef DRIFTSPEC_BIND_FRAGMENTS_HPP
#define DRIFTSPEC_BIND_FRAGMENTS_HPP

#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "drift/ds/bind/Fragment.hpp"
#include "drift/ds/model/Specs.hpp"

namespace drift {
namespace ds {
namespace bind {

/// Each file's fragment as the last bind left it, by path, kept from one bind of a workspace to the next (DS-1255),
/// beside its parsed tree: a file read the same is written again from it rather than bound. Only the last bind's are
/// kept. What names an artefact is the specs (REQ-00906-1, REQ-00907-1): their names, their folders and the top
/// packages written, which every file reads, and the spec of the file itself; a change of any lets its fragments go.
class Fragments {
 public:
  /// A bind begins, of files read in `specs`; what the last one left in other specs is let go.
  void begin(const model::Specs& specs);
  /// The fragment the last bind left for `path`, read now in `spec`, handed over: none when there is none, or the
  /// file was read in another spec.
  std::optional<Fragment> take(const std::string& path, const std::string& spec);
  /// What this bind leaves for `path`, read in `spec`; `replayed` when it was written again rather than bound.
  void keep(const std::string& path, const std::string& spec, Fragment fragment, bool replayed);
  /// The bind ends: what it left is what the next one takes, and the files it no longer reads are let go.
  void end();

  /// Whether it holds none for the next bind.
  bool empty() const { return held_.empty(); }
  /// How many files the last bind wrote again from their fragment, and how many it bound.
  std::size_t replayed() const { return replayed_; }
  std::size_t bound() const { return bound_; }

 private:
  std::vector<std::string> names_;             ///< the specs' names, as the last bind read them
  std::vector<std::string> folders_;           ///< their folders
  std::set<std::string> written_;              ///< the top packages written
  std::map<std::string, std::string> specOf_;  ///< each file's spec, as the bind that left its fragment read it
  std::map<std::string, std::string> nextSpecOf_;
  std::map<std::string, Fragment> held_;  ///< what the last bind left, by path
  std::map<std::string, Fragment> next_;  ///< what this one leaves
  std::size_t replayed_ = 0;
  std::size_t bound_ = 0;
};

}  // namespace bind
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_BIND_FRAGMENTS_HPP
