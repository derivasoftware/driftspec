#ifndef DRIFTSPEC_APP_GITVERSIONS_HPP
#define DRIFTSPEC_APP_GITVERSIONS_HPP

#include <cstdio>
#include <functional>
#include <string>
#include <utility>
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
  /// Each version of a line, oldest first, handed to `visit` with the folder's .ds files at it, as filesAt reads them:
  /// read in three git processes for the whole line, not two per version (DS-1250). The first version's tree, what
  /// each later one changed in the folder against its first parent, and every file's content, read as the line goes.
  /// A line whose changes git does not give in its own order, or whose first version is off the last one's first-parent
  /// line (a side branch's commit, or no ancestor of it), is read version by version, as filesAt reads it.
  void along(const std::vector<Revision>& line, const std::function<void(const Revision&, const api::Files&)>& visit) const;

 private:
  /// The folder's .ds files at a revision as ls-tree lists them: each one's object and its path under the folder.
  std::vector<std::pair<std::string, std::string>> blobsAt(const std::string& revision) const;
  /// Whether a path git names is one of the folder's .ds files, and the path under the folder when it is.
  bool ofTheFolder(const std::string& path, std::string& out_under) const;
  /// The name a file under the folder is handed by: as Disk names the files of the folder on the disk.
  std::string named(const std::string& under) const;
  /// One object's content from cat-file --batch's output, read as it comes: "<object> blob <size>\n<content>\n".
  static bool nextBlob(FILE* batch, std::string& out_text);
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
