#ifndef DRIFTSPEC_APP_DISK_HPP
#define DRIFTSPEC_APP_DISK_HPP

#include <string>
#include <vector>

#include "drift/ds/api/Workspace.hpp"

namespace drift {
namespace ds {
namespace app {

/// What the command line reads from the disk (DS-83, DS-409): whether a path is a workspace, a workspace's files as
/// the Api takes them, a file read whole (a stylesheet, a render-IR document) and the title a workspace's page has.
class Disk {
 public:
  static bool isDirectory(const std::string& path);
  /// Whether any .ds file lies under a directory: a directory with none is not a workspace (a mistyped path, most often).
  static bool holdsDesign(const std::string& dir);
  /// Why `dir` is not a workspace, as ds says it: not a directory, or one with no .ds file under it; "" when it is one.
  static std::string whyNoWorkspace(const std::string& dir);
  /// Every .ds file under `dir`, by its path, read whole as it is on the disk, in the order of their paths; a file that
  /// cannot be read fails, std::runtime_error "cannot read <path>".
  static api::Files files(const std::string& dir);
  /// Every .ds file under each of `dirs`, the specs a command was given (REQ-00906-1): its workspace, then --with's.
  static api::Files filesOf(const std::vector<std::string>& dirs);
  /// The specs a command reads: its workspace, then those --with names, in that order (REQ-00906-1).
  static std::vector<std::string> specsOf(const std::string& workspace, const std::vector<std::string>& with);
  /// Why one of `dirs` is not a workspace, the first that is not, as whyNoWorkspace says it; "" when each is one.
  static std::string whyNotWorkspaces(const std::vector<std::string>& dirs);
  /// Whether a file can be opened to be read.
  static bool readable(const std::string& path);
  /// A file read whole; "" when it cannot be read.
  static std::string read(const std::string& path);
  /// The tests that cite each verification, read from the file --tests names (REQ-01770-2); none when `path` is "". One
  /// that cannot be read, or is no such document, fails, std::invalid_argument saying which file and what is wrong.
  static api::CitedTests testsOf(const std::string& path);
  /// A folder made, with every folder above it that is missing; whether it is there after (DS-898).
  static bool makeFolder(const std::string& dir);
  /// The user's home folder, from HOME (USERPROFILE on Windows); "" when neither is set (DS-898).
  static std::string home();
  /// What a workspace's page is titled after: the last name of its path, the slashes after it left out.
  static std::string titleOf(std::string dir);
  /// The path of `name` inside `dir`, written as the system writes paths: '\\' between them on Windows (DS-915).
  static std::string inside(const std::string& dir, const std::string& name);
};

}  // namespace app
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_APP_DISK_HPP
