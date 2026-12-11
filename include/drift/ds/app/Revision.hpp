#ifndef DRIFTSPEC_APP_REVISION_HPP
#define DRIFTSPEC_APP_REVISION_HPP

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
};

}  // namespace app
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_APP_REVISION_HPP
