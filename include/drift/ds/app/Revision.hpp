#ifndef DRIFTSPEC_APP_REVISION_HPP
#define DRIFTSPEC_APP_REVISION_HPP

#include <cstdint>
#include <string>

namespace drift {
namespace ds {
namespace app {

/// One commit of a workspace's history as git names it (DS-1082): its id, the first line of its message, its author
/// and the day it was committed (YYYY-MM-DD).
struct Revision {
  std::string id;
  std::string title;
  std::string author;
  std::string date;
  std::int64_t mr = 0;  ///< the merge request a merge commit names (DS-1153); 0 for any other commit
  std::string about;    ///< that merge request's own title, as the merge's message carries it
};

}  // namespace app
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_APP_REVISION_HPP
