#include "drift/ds/model/Specs.hpp"

#include <algorithm>
#include <cctype>
#include <stdexcept>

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
  const std::size_t colon = written.find(':');
  if (colon != std::string::npos && written.compare(colon, 2, "::") != 0) return written.substr(0, colon);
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
  std::map<std::string, std::size_t> folderOf;  // each file's folder, by index
  std::vector<std::set<std::string>> writes(starts.size());
  for (const auto& file : tops) {
    std::size_t best = 0, length = 0;
    for (std::size_t i = 0; i < starts.size(); ++i) {
      const std::string& s = starts[i];
      const bool under = file.first.size() > s.size() && file.first.compare(0, s.size(), s) == 0 && file.first[s.size()] == '/';
      if (under && s.size() > length) {
        best = i;
        length = s.size();
      }
    }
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
  const std::size_t colon = written.find(':');
  if (colon == std::string::npos || written.compare(colon, 2, "::") == 0) return several() ? specOf(file) + ":" + written : written;
  const std::string spec = written.substr(0, colon);
  if (!reads(spec)) return "";
  return several() ? written : written.substr(colon + 1);
}

}  // namespace model
}  // namespace ds
}  // namespace drift
