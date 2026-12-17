#ifndef DRIFTSPEC_API_WRITTENVERDICT_HPP
#define DRIFTSPEC_API_WRITTENVERDICT_HPP

#include <string>

namespace drift {
namespace ds {
namespace api {

/// A file a retired construct was taken out of, as written, and whether it gives E-SYNTAX so: what ds history keeps of
/// the version before, so a file written the same is not parsed again (DS-1248).
struct WrittenVerdict {
  std::string text;
  bool breaks = false;
};

}  // namespace api
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_API_WRITTENVERDICT_HPP
