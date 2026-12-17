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

std::vector<std::pair<std::string, std::string>> GitVersions::blobsAt(const std::string& revision) const {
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
    std::string under;
    if (ofTheFolder(row.substr(tab + 1), under)) blobs.emplace_back(row.substr(second + 1, tab - second - 1), under);
  }
  return blobs;
}

bool GitVersions::ofTheFolder(const std::string& path, std::string& out_under) const {
  if (path.size() <= 3 || path.compare(path.size() - 3, 3, ".ds") != 0 || path.compare(0, prefix_.size(), prefix_) != 0) return false;
  out_under = path.substr(prefix_.size());
  return true;
}

std::string GitVersions::named(const std::string& under) const { return (std::filesystem::path(folder_) / under).generic_string(); }

api::Files GitVersions::filesAt(const std::string& revision) const {
  if (!why_.empty()) throw std::invalid_argument(why_);
  checked(revision);
  const std::vector<std::pair<std::string, std::string>> blobs = blobsAt(revision);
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
    out.emplace(named(blob.second), batch.substr(line + 1, size));
    at = line + 1 + size + 1;
  }
  return out;
}

void GitVersions::along(const std::vector<Revision>& line, const std::function<void(const Revision&, const api::Files&)>& visit) const {
  if (!why_.empty()) throw std::invalid_argument(why_);
  if (line.empty()) return;
  for (const Revision& revision : line) checked(revision.id);
  // what each later version changed in the folder, against its first parent, in one git: -z raw records, a commit as
  // "\x01<id>", then ":<mode> <mode> <object> <object> <status>" and its path for each file it changed
  struct Change {
    bool gone;           // deleted, or no longer a file (a link, a submodule)
    std::string object;  // what it holds now
    std::string under;   // its path under the folder
  };
  std::vector<std::pair<std::string, std::vector<Change>>> changed;  // per commit, in the line's order
  if (line.size() > 1) {
    std::string raw;
    if (!run("git -C " + quoted(root_) + " log --first-parent -m --reverse --raw -z --no-abbrev --no-renames --format=%x01%H " +
                 quoted(line.front().id + ".." + line.back().id) + " -- " + quoted(prefix_.empty() ? "." : prefix_),
             raw))
      throw std::invalid_argument("git cannot read the changes of " + line.front().id + ".." + line.back().id);
    std::vector<std::string> fields;
    for (size_t start = 0; start < raw.size();) {
      size_t end = raw.find('\0', start);
      if (end == std::string::npos) end = raw.size();
      std::string field = raw.substr(start, end - start);
      start = end + 1;
      while (!field.empty() && (field.front() == '\n' || field.front() == '\r')) field.erase(0, 1);
      if (!field.empty()) fields.push_back(std::move(field));
    }
    for (size_t i = 0; i < fields.size(); ++i) {
      if (fields[i].front() == '\x01') {
        changed.push_back({fields[i].substr(1), {}});
        continue;
      }
      if (fields[i].front() != ':' || changed.empty() || i + 1 >= fields.size()) continue;
      const std::string& meta = fields[i];  // ":<mode> <mode> <object> <object> <status>"
      const std::string& path = fields[++i];
      const size_t a = meta.find(' '), b = meta.find(' ', a + 1), c = meta.find(' ', b + 1), d = meta.find(' ', c + 1);
      if (d == std::string::npos) continue;
      std::string under;
      if (!ofTheFolder(path, under)) continue;
      const std::string mode = meta.substr(a + 1, b - a - 1);
      const bool file = mode == "100644" || mode == "100755";
      changed.back().second.push_back({!file || meta[d + 1] == 'D', file ? meta.substr(c + 1, d - c - 1) : "", under});
    }
  }
  bool inOrder = changed.size() + 1 == line.size();
  for (size_t k = 0; inOrder && k < changed.size(); ++k) inOrder = changed[k].first == line[k + 1].id;
  // the changes are each commit's against its first parent: laid over the first version's tree only when that version
  // is on the last one's first-parent line, which it is when the oldest commit of that line after it has it as its
  // first parent. A first version on a side branch, or no ancestor at all, is read version by version (DS-1250)
  if (inOrder && line.size() > 1) {
    std::string chain;
    inOrder =
        run("git -C " + quoted(root_) + " rev-list --first-parent --reverse --parents " + quoted(line.front().id + ".." + line.back().id),
            chain);
    const size_t space = chain.find(' ');
    inOrder = inOrder && space != std::string::npos && chain.compare(space + 1, line.front().id.size(), line.front().id) == 0;
    const size_t after = space + 1 + line.front().id.size();
    inOrder = inOrder && after <= chain.size() && (after == chain.size() || chain[after] == ' ' || chain[after] == '\n');
  }
  if (!inOrder) {  // a line git does not give in its own order, or one that starts off it: version by version
    for (const Revision& revision : line) visit(revision, filesAt(revision.id));
    return;
  }
  // every object the line reads, in the order it reads them: the first version's files, then what each one changed
  const std::vector<std::pair<std::string, std::string>> first = blobsAt(line.front().id);
  const std::filesystem::path asked =
      std::filesystem::temp_directory_path() /
      ("ds-history-" + std::to_string(DS_GETPID()) + "-" + std::to_string(std::hash<std::string>{}(root_ + line.back().id)) + ".txt");
  {
    std::ofstream list(asked, std::ios::binary | std::ios::trunc);
    for (const auto& blob : first) list << blob.first << "\n";
    for (const auto& step : changed)
      for (const Change& change : step.second)
        if (!change.gone) list << change.object << "\n";
  }
  struct Removed {
    std::filesystem::path path;
    ~Removed() {
      std::error_code ignored;
      std::filesystem::remove(path, ignored);
    }
  } removed{asked};
  // read as the line goes: the batch is never held whole, only the version at hand
  std::unique_ptr<FILE, int (*)(FILE*)> batch(
      DS_POPEN(("git -C " + quoted(root_) + " cat-file --batch < " + quoted(asked.string()) + DS_QUIET).c_str(), DS_READ), DS_PCLOSE);
  if (!batch) throw std::invalid_argument("git cannot read the files of " + line.front().id);
  api::Files files;
  for (const auto& blob : first) {
    std::string text;
    if (!nextBlob(batch.get(), text)) throw std::invalid_argument("git wrote less than it was asked for at " + line.front().id);
    files.emplace(named(blob.second), std::move(text));
  }
  visit(line.front(), files);
  for (size_t k = 0; k < changed.size(); ++k) {
    for (const Change& change : changed[k].second) {
      if (change.gone) {
        files.erase(named(change.under));
        continue;
      }
      std::string text;
      if (!nextBlob(batch.get(), text)) throw std::invalid_argument("git wrote less than it was asked for at " + line[k + 1].id);
      files[named(change.under)] = std::move(text);
    }
    visit(line[k + 1], files);
  }
  if (DS_PCLOSE(batch.release()) != 0) throw std::invalid_argument("git cannot read the files of " + line.back().id);
}

bool GitVersions::nextBlob(FILE* batch, std::string& out_text) {
  std::string header;
  for (int c; (c = std::fgetc(batch)) != EOF && c != '\n';) header += static_cast<char>(c);
  const size_t space = header.rfind(' ');
  if (space == std::string::npos || header.compare(space, std::string::npos, " missing") == 0) return false;
  const size_t size = std::stoul(header.substr(space + 1));
  out_text.assign(size, '\0');
  if (size > 0 && std::fread(&out_text[0], 1, size, batch) != size) return false;
  return std::fgetc(batch) == '\n';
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
