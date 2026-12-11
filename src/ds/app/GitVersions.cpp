#include "drift/ds/app/GitVersions.hpp"

#include <cstdio>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <utility>

#ifdef _WIN32
#define DS_POPEN _popen
#define DS_PCLOSE _pclose
#define DS_QUIET " 2>NUL"
#define DS_READ "rb"
#else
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
  // tab-separated: id, author, day, subject; the subject last, so a tab in it stays in it
  const std::string format = " --format=%H%x09%an%x09%ad%x09%s --date=short ";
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
    size_t end = text.find('\n', start);
    if (end == std::string::npos) end = text.size();
    const std::string row = text.substr(start, end - start);
    start = end + 1;
    const size_t a = row.find('\t'), b = row.find('\t', a + 1), c = row.find('\t', b + 1);
    if (a == std::string::npos || b == std::string::npos || c == std::string::npos) continue;
    out.push_back({row.substr(0, a), row.substr(c + 1), row.substr(a + 1, b - a - 1), row.substr(b + 1, c - b - 1)});
  }
  return out;
}

api::Files GitVersions::filesAt(const std::string& revision) const {
  if (!why_.empty()) throw std::invalid_argument(why_);
  checked(revision);
  std::string tar;
  if (!run("git -C " + quoted(root_) + " archive --format=tar " + quoted(revision) + (prefix_.empty() ? "" : " " + quoted(prefix_)), tar))
    throw std::invalid_argument("git cannot read " + revision);
  // a tar: 512-byte headers, each followed by its content padded to 512; ustar names a long path in its prefix field
  api::Files out;
  for (size_t at = 0; at + 512 <= tar.size();) {
    const char* header = tar.data() + at;
    if (header[0] == 0) break;
    std::string name(header, strnlen(header, 100));
    const std::string longer(header + 345, strnlen(header + 345, 155));
    if (!longer.empty()) name = longer + "/" + name;
    const size_t size = std::stoul(std::string(header + 124, 12), nullptr, 8);
    const char type = header[156];
    if ((type == '0' || type == 0) && name.size() > 3 && name.compare(name.size() - 3, 3, ".ds") == 0 &&
        name.compare(0, prefix_.size(), prefix_) == 0)
      out.emplace((std::filesystem::path(folder_) / name.substr(prefix_.size())).generic_string(), tar.substr(at + 512, size));
    at += 512 + (size + 511) / 512 * 512;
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

std::string GitVersions::quoted(const std::string& text) {
#ifdef _WIN32
  return "\"" + text + "\"";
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
