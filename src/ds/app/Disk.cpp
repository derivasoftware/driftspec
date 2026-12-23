#include "drift/ds/app/Disk.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace drift {
namespace ds {
namespace app {

bool Disk::isDirectory(const std::string& path) {
  std::error_code error;
  return std::filesystem::is_directory(path, error);
}

bool Disk::holdsDesign(const std::string& dir) {
  std::error_code error;
  for (std::filesystem::recursive_directory_iterator it(dir, error), end; !error && it != end; it.increment(error))
    if (it->is_regular_file() && it->path().extension() == ".ds") return true;
  return false;
}

std::string Disk::whyNoWorkspace(const std::string& dir) {
  // every command then ends in the door's outcome, exit 2: the command line names no design (DS-83)
  std::error_code error;
  const bool there = std::filesystem::exists(dir, error);
  if (error) return "cannot read " + dir + ": it cannot be opened";  // a folder above it is closed: nobody can say it is not there
  if (!there) return "cannot read " + dir + ": it does not exist";   // not "not a directory" (DS-859)
  if (!isDirectory(dir)) return "cannot read " + dir + ": not a directory";
  if (!holdsDesign(dir)) return "no .ds file under " + dir + ": it is not a workspace";
  return "";
}

// read as the parser has read a directory: every .ds file under it, in the order of their paths, each one whole as
// bytes; what the directory or a file refuses fails, and the command line says it, exit 2 (DS-279)
api::Files Disk::files(const std::string& dir) {
  std::vector<std::string> paths;
  for (const auto& entry : std::filesystem::recursive_directory_iterator(dir))
    // named with '/' on every system: a file's name in a finding or a drawing is the same on Windows (DS-915)
    if (entry.is_regular_file() && entry.path().extension() == ".ds") paths.push_back(entry.path().generic_string());
  std::sort(paths.begin(), paths.end());
  api::Files files;
  for (const auto& path : paths) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot read " + path);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    files.emplace(path, buffer.str());
  }
  return files;
}

api::Files Disk::filesOf(const std::vector<std::string>& dirs) {
  api::Files files;
  for (const auto& dir : dirs) files.merge(Disk::files(dir));  // a file under two of them is read once
  return files;
}

std::vector<std::string> Disk::specsOf(const std::string& workspace, const std::vector<std::string>& with) {
  std::vector<std::string> specs{workspace};
  specs.insert(specs.end(), with.begin(), with.end());
  return specs;
}

std::string Disk::whyNotWorkspaces(const std::vector<std::string>& dirs) {
  for (const auto& dir : dirs) {
    const std::string why = whyNoWorkspace(dir);
    if (!why.empty()) return why;
  }
  return "";
}

std::string Disk::inside(const std::string& dir, const std::string& name) { return (std::filesystem::path(dir) / name).string(); }

bool Disk::readable(const std::string& path) { return static_cast<bool>(std::ifstream(path)); }

bool Disk::makeFolder(const std::string& dir) {
  std::error_code failed;
  std::filesystem::create_directories(dir, failed);
  return std::filesystem::is_directory(dir, failed);
}

std::string Disk::home() {
  for (const char* name : {"HOME", "USERPROFILE"})
    if (const char* value = std::getenv(name); value && *value) return value;
  return "";
}

std::string Disk::read(const std::string& path) {
  std::ifstream in(path);
  std::stringstream buffer;
  buffer << in.rdbuf();
  return buffer.str();
}

api::CitedTests Disk::testsOf(const std::string& path) {
  if (path.empty()) return {};
  if (isDirectory(path) || !readable(path)) throw std::invalid_argument("cannot read the tests from " + path);
  try {
    return api::CitedTests::of(read(path));
  } catch (const std::invalid_argument& e) {
    throw std::invalid_argument("cannot read the tests from " + path + ": " + e.what());
  }
}

std::string Disk::titleOf(std::string dir) {
  dir = std::filesystem::path(dir).generic_string();  // Windows' '\\' too (DS-915)
  while (dir.size() > 1 && dir.back() == '/') dir.pop_back();
  const auto slash = dir.find_last_of('/');
  return slash == std::string::npos ? dir : dir.substr(slash + 1);
}

}  // namespace app
}  // namespace ds
}  // namespace drift
