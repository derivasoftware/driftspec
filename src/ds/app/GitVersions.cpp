#include "drift/ds/app/GitVersions.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <process.h>
#define DS_GETPID _getpid
#define DS_POPEN _popen
#define DS_PCLOSE _pclose
#define DS_QUIET " 2>NUL"
#define DS_READ "rb"
#else
#include <unistd.h>
#define DS_GETPID getpid
#define DS_QUIET " 2>/dev/null"
#define DS_READ "r"
#define DS_POPEN popen
#define DS_PCLOSE pclose
#endif

namespace drift {
namespace ds {
namespace app {

GitVersions::GitVersions(std::string folder) : folder_(std::move(folder)) {
  std::string top, prefix;
  if (!run("git -C " + quoted(folder_) + " rev-parse --show-toplevel", top) ||
      !run("git -C " + quoted(folder_) + " rev-parse --show-prefix", prefix)) {
    why_ = folder_ + " is not inside a git work tree (or git is not on the PATH): its history cannot be read";
    return;
  }
  while (!top.empty() && (top.back() == '\n' || top.back() == '\r')) top.pop_back();
  while (!prefix.empty() && (prefix.back() == '\n' || prefix.back() == '\r')) prefix.pop_back();
  root_ = top;
  prefix_ = prefix;
}

std::vector<Revision> GitVersions::line(const std::string& from, const std::string& to) const {
  if (!why_.empty()) throw std::invalid_argument(why_);
  const std::string last = to.empty() ? "HEAD" : to;
  checked(last);
  if (!from.empty()) checked(from);
  // one record per commit, ended by RS: tab-separated id, author, day and subject, the subject last so a tab in it
  // stays in it, then US and the body, whose merge request a merge commit names (DS-1153)
  const std::string format = " --format=%H%x09%an%x09%ad%x09%s%x1f%b%x1e --date=short ";
  const std::string range = from.empty() ? quoted(last) : quoted(from + ".." + last);
  std::string text;
  if (!run("git -C " + quoted(root_) + " log --first-parent --reverse" + format + range + " -- " + quoted(prefix_.empty() ? "." : prefix_),
           text))
    throw std::invalid_argument("git does not know " + (from.empty() ? last : from + ".." + last));
  std::vector<Revision> out;
  if (!from.empty()) {  // the first version is `from` itself, the base the range moves from
    std::string at;
    if (!run("git -C " + quoted(root_) + " log -1" + format + quoted(from), at)) throw std::invalid_argument("git does not know " + from);
    text = at + text;
  }
  size_t start = 0;
  while (start < text.size()) {
    size_t end = text.find('\x1e', start);
    if (end == std::string::npos) end = text.size();
    std::string record = text.substr(start, end - start);
    start = end + 1;
    while (!record.empty() && (record.front() == '\n' || record.front() == '\r')) record.erase(0, 1);
    const size_t us = record.find('\x1f');
    const std::string row = record.substr(0, us);
    const std::string body = us == std::string::npos ? "" : record.substr(us + 1);
    const size_t a = row.find('\t'), b = row.find('\t', a + 1), c = row.find('\t', b + 1);
    if (a == std::string::npos || b == std::string::npos || c == std::string::npos) continue;
    Revision revision{row.substr(0, a), row.substr(c + 1), row.substr(a + 1, b - a - 1), row.substr(b + 1, c - b - 1), 0, ""};
    mergeRequestOf(body, revision);
    out.push_back(std::move(revision));
  }
  return out;
}

api::Files GitVersions::filesAt(const std::string& revision) const {
  if (!why_.empty()) throw std::invalid_argument(why_);
  checked(revision);
  // the tree as git holds it, not as git archive exports it: export-ignore and export-subst do not apply here.
  // ls-tree -z: "<mode> <type> <object>\t<path>\0" for every file under the folder, every path whole
  std::string tree;
  if (!run("git -C " + quoted(root_) + " ls-tree -r -z --full-tree " + quoted(revision) + " -- " + quoted(prefix_.empty() ? "." : prefix_),
           tree))
    throw std::invalid_argument("git cannot read " + revision);
  std::vector<std::pair<std::string, std::string>> blobs;  // object, path under the folder
  for (size_t start = 0; start < tree.size();) {
    size_t end = tree.find('\0', start);
    if (end == std::string::npos) end = tree.size();
    const std::string row = tree.substr(start, end - start);
    start = end + 1;
    const size_t tab = row.find('\t'), first = row.find(' '), second = row.find(' ', first + 1);
    if (tab == std::string::npos || second == std::string::npos || row.compare(first + 1, second - first - 1, "blob") != 0) continue;
    if (row.compare(0, first, "120000") == 0) continue;  // a symbolic link: its blob is the path it points to, not a file
    const std::string path = row.substr(tab + 1);
    if (path.size() > 3 && path.compare(path.size() - 3, 3, ".ds") == 0 && path.compare(0, prefix_.size(), prefix_) == 0)
      blobs.emplace_back(row.substr(second + 1, tab - second - 1), path.substr(prefix_.size()));
  }
  api::Files out;
  if (blobs.empty()) return out;
  // every file's content in one git: cat-file --batch reads the objects named on its input, one per line, and writes
  // each as "<object> blob <size>\n<content>\n", in the order asked
  const std::filesystem::path asked =
      std::filesystem::temp_directory_path() /
      ("ds-history-" + std::to_string(DS_GETPID()) + "-" + std::to_string(std::hash<std::string>{}(root_ + revision)) + ".txt");
  {
    std::ofstream list(asked, std::ios::binary | std::ios::trunc);
    for (const auto& blob : blobs) list << blob.first << "\n";
  }
  std::string batch;
  const bool read = run("git -C " + quoted(root_) + " cat-file --batch < " + quoted(asked.string()), batch);
  std::error_code ignored;
  std::filesystem::remove(asked, ignored);
  if (!read) throw std::invalid_argument("git cannot read the files of " + revision);
  size_t at = 0;
  for (const auto& blob : blobs) {
    const size_t line = batch.find('\n', at);
    if (line == std::string::npos) throw std::invalid_argument("git wrote less than it was asked for at " + revision);
    const std::string header = batch.substr(at, line - at);
    const size_t size = std::stoul(header.substr(header.rfind(' ') + 1));
    out.emplace((std::filesystem::path(folder_) / blob.second).generic_string(), batch.substr(line + 1, size));
    at = line + 1 + size + 1;
  }
  return out;
}

bool GitVersions::run(const std::string& command, std::string& out_text) {
  out_text.clear();
  std::unique_ptr<FILE, int (*)(FILE*)> pipe(DS_POPEN((command + DS_QUIET).c_str(), DS_READ), DS_PCLOSE);  // git's errors unread
  if (!pipe) return false;
  char buffer[65536];
  for (size_t n; (n = std::fread(buffer, 1, sizeof buffer, pipe.get())) > 0;) out_text.append(buffer, n);
  return DS_PCLOSE(pipe.release()) == 0;
}

void GitVersions::mergeRequestOf(const std::string& body, Revision& out_revision) {
  // GitLab's merge commit: the merge request's title on the body's first line, "See merge request <path>!<n>" last
  static const std::string kSee = "See merge request ";
  const size_t see = body.rfind(kSee);
  if (see == std::string::npos) return;
  const size_t bang = body.find('!', see + kSee.size());
  const size_t line = body.find('\n', see);
  if (bang == std::string::npos || (line != std::string::npos && bang > line)) return;
  std::int64_t number = 0;
  size_t at = bang + 1;
  for (; at < body.size() && body[at] >= '0' && body[at] <= '9'; ++at) number = number * 10 + (body[at] - '0');
  if (at == bang + 1) return;
  out_revision.mr = number;
  size_t first = body.find_first_not_of("\r\n");
  if (first == std::string::npos || first >= see) return;
  const size_t eol = body.find_first_of("\r\n", first);
  out_revision.about = body.substr(first, (eol == std::string::npos ? body.size() : eol) - first);
}

std::string GitVersions::quoted(const std::string& text) {
#ifdef _WIN32
  // cmd hands the line to git, whose C runtime reads \" as a quote inside a quoted word
  std::string out = "\"";
  for (const char c : text) out += c == '"' ? std::string("\\\"") : std::string(1, c);
  return out + "\"";
#else
  std::string out = "'";
  for (const char c : text) out += c == '\'' ? std::string("'\\''") : std::string(1, c);
  return out + "'";
#endif
}

void GitVersions::checked(const std::string& revision) {
  if (revision.empty()) throw std::invalid_argument("an empty revision");
  for (const char c : revision) {
    const bool fine = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '/' ||
                      c == '~' || c == '^' || c == '-';
    if (!fine) throw std::invalid_argument("a revision is letters, digits and . _ / ~ ^ -: " + revision);
  }
  if (revision.front() == '-') throw std::invalid_argument("a revision does not start with -: " + revision);
}

}  // namespace app
}  // namespace ds
}  // namespace drift
