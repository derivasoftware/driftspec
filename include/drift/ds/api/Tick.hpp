#ifndef DRIFTSPEC_API_TICK_HPP
#define DRIFTSPEC_API_TICK_HPP

#include <string>

namespace drift {
namespace ds {
namespace api {

/// One step of a design's history as a strip shows it (DS-1082): the revision it was read at, the first line of its
/// message, its author and its day.
struct Tick {
  std::string revision;
  std::string title;
  std::string author;
  std::string date;
};

}  // namespace api
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_API_TICK_HPP
