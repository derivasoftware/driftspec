#include "drift/ds/model/Specs.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <set>
#include <stdexcept>

#include "drift/core/workspace/QualifiedNames.hpp"
#include "drift/core/workspace/Workspace.hpp"
#include "drift/ds/model/Spelling.hpp"

namespace drift {
namespace ds {
namespace model {

std::string Specs::trimmed(std::string folder) {
  while (folder.size() > 1 && folder.back() == '/') folder.pop_back();
  return folder;
}

std::string Specs::lastPart(const std::string& folder) {
  const std::size_t cut = folder.rfind('/');
  return cut == std::string::npos ? folder : folder.substr(cut + 1);
}

std::string Specs::specIn(const std::string& written) {
  // spec:ID by driftcore's one reading of a root prefix (DS-1005), else the top package of p@m::X
  const std::string root = drift::core::workspace::QualifiedNames::split(written).root;
  if (!root.empty()) return root;
  const std::size_t at = written.find('@');
  return at == std::string::npos ? "" : written.substr(0, at);
}

Specs Specs::of(const std::vector<std::string>& folders, const std::map<std::string, std::vector<std::string>>& tops) {
  Specs specs;
  for (const auto& file : tops)
    for (const std::string& top : file.second) specs.written_.insert(top);
  if (folders.empty()) return specs;  // files of no folder: one spec, with no name
  std::vector<std::string> starts;
  for (const std::string& f : folders) starts.push_back(trimmed(f));
  specs.folders_ = starts;
  // each file's folder, by index: the deepest it lies in, by driftcore's workspace (folder by folder, normalised); a
  // file of none is of the first. The roots are named once the names are known, below; a placeholder name each here.
  // A folder given twice is one root, its files the first's; the names below then clash and say so, as before.
  std::vector<drift::core::workspace::Root> unnamed;
  std::vector<std::size_t> given;  // the place in `starts` of each root
  std::set<std::filesystem::path> seen;
  for (std::size_t i = 0; i < starts.size(); ++i) {
    // driftcore's rule for a root's folder, so a folder given twice is deduped as the Workspace would refuse it (DS-1012)
    if (!seen.insert(drift::core::workspace::Workspace::normalFolder(starts[i])).second) continue;
    unnamed.push_back({"spec" + std::to_string(i), starts[i]});
    given.push_back(i);
  }
  const drift::core::workspace::Workspace located(unnamed);
  std::map<std::string, std::size_t> folderOf;
  std::vector<std::set<std::string>> writes(starts.size());
  for (const auto& file : tops) {
    const std::size_t best = given[located.rootOf(file.first).value_or(0)];
    folderOf[file.first] = best;
    writes[best].insert(file.second.begin(), file.second.end());
  }
  specs.names_.assign(starts.size(), "");
  for (std::size_t i = 0; i < starts.size(); ++i) {
    std::vector<std::string> own;  // what this folder writes and no other does
    for (const std::string& top : writes[i]) {
      bool elsewhere = false;
      for (std::size_t j = 0; j < starts.size() && !elsewhere; ++j) elsewhere = j != i && writes[j].count(top) > 0;
      if (!elsewhere) own.push_back(top);
    }
    if (own.size() == 1) specs.names_[i] = own.front();
  }
  // a folder that writes no top package alone (another copies it) takes the one it writes that no spec is named after
  for (std::size_t i = 0; i < starts.size(); ++i) {
    if (!specs.names_[i].empty()) continue;
    std::vector<std::string> free;
    for (const std::string& top : writes[i])
      if (std::find(specs.names_.begin(), specs.names_.end(), top) == specs.names_.end()) free.push_back(top);
    specs.names_[i] = free.size() == 1 ? free.front() : lastPart(starts[i]);
  }
  for (std::size_t i = 0; i < starts.size(); ++i)  // one name, two specs: spec:ID would mean either (REQ-00906-1)
    for (std::size_t j = i + 1; j < starts.size(); ++j)
      if (specs.names_[i] == specs.names_[j])
        throw std::invalid_argument("the specs " + starts[i] + " and " + starts[j] + " are both named " + specs.names_[i] +
                                    ": give each a top package that only it writes, to be named after");
  for (const auto& f : folderOf) specs.byFile_[f.first] = specs.names_[f.second];
  return specs;
}

std::string Specs::specOf(const std::string& file) const {
  if (!several()) return "";
  const auto it = byFile_.find(file);
  return it == byFile_.end() ? names_.front() : it->second;
}

bool Specs::reads(const std::string& x) const {
  for (const std::string& n : names_)
    if (n == x) return true;
  return !several() && writes(x);
}

bool Specs::namesUnread(const std::string& identity) const {
  const std::size_t at = identity.find('@');
  if (written_.empty()) return false;                    // read from no spec: nothing is known to be missing
  if (at == std::string::npos || at == 0) return false;  // not written whole: a name of the spec it is written in
  const std::string top = identity.substr(0, at);
  if (writes(top)) return false;
  for (const std::string& w : written_)
    if (Spelling::oneEditApart(w, top)) return false;
  return true;
}

bool Specs::mentionsUnread(const std::string& text) const {
  std::string name;
  for (std::size_t i = 0; i <= text.size(); ++i) {
    const char c = i < text.size() ? text[i] : ' ';
    const bool part = std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '@' || c == ':' || c == '-';
    if (part) {
      name += c;
      continue;
    }
    if (!name.empty() && namesUnread(name)) return true;
    name.clear();
  }
  return false;
}

std::string Specs::artefact(const std::string& written, const std::string& file) const {
  const drift::core::workspace::Qualified q = drift::core::workspace::QualifiedNames::split(written);  // DS-1005
  if (q.root.empty()) return several() ? specOf(file) + ":" + written : written;
  if (!reads(q.root)) return "";
  return several() ? written : q.local;
}

}  // namespace model
}  // namespace ds
}  // namespace drift
