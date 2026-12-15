#ifndef DRIFTSPEC_API_TICK_HPP
#define DRIFTSPEC_API_TICK_HPP

#include <cstdint>
#include <string>

namespace drift {
namespace ds {
namespace api {

/// One step of a design's history as a strip shows it (DS-1082): the revision it was read at, the first line of its
/// message, its author and its day; for a merge request's merge, its number and its own title (DS-1153), 0 and ""
/// for any other commit; and, for a version read without a construct the grammar has retired, how it was read:
/// "without extern (DS-18)", "" for one read as written (DS-1154).
struct Tick {
  std::string revision;
  std::string title;
  std::string author;
  std::string date;
  std::int64_t mr = 0;
  std::string about;
  std::string read;
};

}  // namespace api
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_API_TICK_HPP
