#ifndef DRIFTSPEC_APP_GITVERSIONS_HPP
#define DRIFTSPEC_APP_GITVERSIONS_HPP

#include <string>
#include <vector>

#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/app/Revision.hpp"

namespace drift {
namespace ds {
namespace app {

/// A workspace's versions as git holds them (DS-1082), read through the git on the PATH, read-only: the commits of its
/// first-parent line that touched the folder, oldest first, and the folder's .ds files at any of them, named as Disk
/// names the files of the folder on the disk, so a version read from git and the one on the disk name a file alike.
/// Nothing is checked out and the work tree is not touched.
class GitVersions {
 public:
  /// The versions of `folder`, a workspace inside a git work tree.
  explicit GitVersions(std::string folder);
  /// Why the folder's versions cannot be read: not inside a git work tree, or no git on the PATH; "" when they can.
  std::string why() const { return why_; }
  /// The commits of the first-parent line that touched the folder, oldest first: from `from` (itself the first, when
  /// given) to `to` (HEAD when ""). A revision git does not know, or one written with other than letters, digits and
  /// . _ / ~ ^ -, is std::invalid_argument.
  std::vector<Revision> line(const std::string& from, const std::string& to) const;
  /// The folder's .ds files at a revision, by path, in the order of their paths; std::invalid_argument for a revision
  /// as line refuses it.
  api::Files filesAt(const std::string& revision) const;

 private:
  /// What a git command writes on its standard output, and whether it ended well.
  static bool run(const std::string& command, std::string& out_text);
  /// A merge commit's merge request, read from its body into `out_revision` (DS-1153): the number GitLab's "See merge
  /// request <path>!<n>" names and the title on the body's first line; nothing for a body that names none.
  static void mergeRequestOf(const std::string& body, Revision& out_revision);
  static std::string quoted(const std::string& text);
  static void checked(const std::string& revision);

  std::string folder_;  ///< as it was given
  std::string root_;    ///< the work tree's top
  std::string prefix_;  ///< the folder under the top, with a trailing '/'; "" at the top
  std::string why_;
};

}  // namespace app
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_APP_GITVERSIONS_HPP
