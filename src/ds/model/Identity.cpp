#include "drift/ds/model/Identity.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

namespace drift {
namespace ds {
namespace model {

// ---- Identity ---------------------------------------------------------------------------------

const std::string Identity::kSequence = "::sequence";
const std::string Identity::kState = "::state";
const std::string Identity::kDiagram = "diagram:";

Identity::Identity(std::string text) : text_(std::move(text)) {}

Identity Identity::ofDiagram(const std::string& name) { return Identity(name.rfind(kDiagram, 0) == 0 ? name : kDiagram + name); }

std::size_t Identity::findOutsideParameters(const std::string& text, const std::string& what, bool last) {
  std::size_t found = std::string::npos;
  int depth = 0;
  for (std::size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (c == '(') ++depth;
    if (c == ')' && depth > 0) --depth;
    // the first character before the whole comparison (DS-685): most positions do not start `what`, and a call per position
    // cost up to 7% of a check's instructions
    if (depth == 0 && c == what[0] && text.compare(i, what.size(), what) == 0) {
      found = i;
      if (!last) return found;
    }
  }
  return found;
}

std::string Identity::lastName() const {
  const auto colons = findOutsideParameters(text_, "::", true);
  const auto at = findOutsideParameters(text_, "@", true);
  const auto cut = colons == std::string::npos ? at : at == std::string::npos ? colons + 1 : std::max(colons + 1, at);
  return cut == std::string::npos ? text_ : text_.substr(cut + 1);
}

Scope Identity::scope() const { return Scope(text_).outer(); }

bool Identity::isQualified() const {
  return findOutsideParameters(text_, "@", false) != std::string::npos || findOutsideParameters(text_, "::", false) != std::string::npos;
}

bool Identity::isAbsolute() const { return findOutsideParameters(text_, "@", false) != std::string::npos; }

bool Identity::within(const Identity& outer) const {
  // read in place, nothing built per comparison (DS-346): outer itself, or outer then :: or /
  const std::string& prefix = outer.text_;
  if (text_.compare(0, prefix.size(), prefix) != 0) return false;
  if (text_.size() == prefix.size()) return true;
  return text_[prefix.size()] == '/' || text_.compare(prefix.size(), 2, "::") == 0;
}

Identity Identity::withArity(std::size_t arity) const { return Identity(text_ + "<" + std::to_string(arity) + ">"); }

Identity Identity::withParameters(const std::string& types) const { return Identity(text_ + "(" + types + ")"); }

Identity Identity::bare() const {
  if (text_.empty() || text_.back() != ')') return *this;
  int depth = 0;
  for (std::size_t i = text_.size(); i-- > 0;) {  // back to the ( that opens the list that closes it
    if (text_[i] == ')') ++depth;
    if (text_[i] == '(' && --depth == 0) return Identity(text_.substr(0, i));
  }
  return *this;
}

std::string Identity::diagramName() const { return text_.rfind(kDiagram, 0) == 0 ? text_.substr(kDiagram.size()) : text_; }

Identity Identity::sequence(const std::string& scenario) const {
  return Identity(text_ + kSequence + (scenario.empty() ? "" : "/" + scenario));
}

Identity Identity::state() const { return Identity(text_ + kState); }

Identity Identity::withScenario(const std::string& scenario) const { return Identity(text_ + "/" + scenario); }

std::size_t Identity::sequenceAt() const {
  for (auto at = text_.find(kSequence); at != std::string::npos; at = text_.find(kSequence, at + 1)) {
    const std::size_t after = at + kSequence.size();
    if (after == text_.size() || text_[after] == '/') return at;
    if (after + 3 >= text_.size() || text_.compare(after, 2, "::") != 0) continue;
    // a message, a frame or a branch: its letter and digits only, the whole segment (b64decode is a name, b1 a branch)
    const char minted = text_[after + 2];
    std::size_t end = after + 3;
    while (end < text_.size() && std::isdigit(static_cast<unsigned char>(text_[end]))) ++end;
    const bool segment = end == text_.size() || text_.compare(end, 2, "::") == 0;
    if ((minted == 'm' || minted == 'f' || minted == 'b') && end > after + 3 && segment) return at;
  }
  return std::string::npos;
}

Identity Identity::behaviour() const {
  const auto at = sequenceAt();
  if (at == std::string::npos) return Identity("");
  const auto end = text_.find("::", at + kSequence.size());  // a message or a frame inside it
  return Identity(end == std::string::npos ? text_ : text_.substr(0, end));
}

std::string Identity::scenario() const {
  const std::string b = behaviour().text_;
  const auto slash = b.find('/', Identity(b).sequenceAt());
  return slash == std::string::npos ? "" : b.substr(slash + 1);
}

Identity Identity::subject() const {
  const auto at = sequenceAt();
  return Identity(at == std::string::npos ? "" : text_.substr(0, at));
}

Identity Identity::machineSubject() const {
  const auto at = text_.rfind(kState);
  return Identity(at != std::string::npos && at + kState.size() == text_.size() ? text_.substr(0, at) : "");
}

Identity Identity::branch(int side) const { return Identity(text_ + "::b" + std::to_string(side)); }

// ---- Scope ------------------------------------------------------------------------------------

Scope::Scope(std::string text) : text_(std::move(text)) {}

Scope Scope::inside(const Identity& package) {
  const std::string& p = package.text();
  return Scope(!p.empty() && p.back() == '@' ? p : p + "@");
}

Identity Scope::qualify(const std::string& name) const {
  if (text_.empty()) return Identity(name);
  if (text_.back() == '@') return Identity(text_ + name);
  return Identity(text_ + "::" + name);
}

std::string Scope::outerOf(const std::string& text) { return text.substr(0, outerLength(text)); }

std::size_t Scope::outerLength(const std::string& text) {
  const auto cut = Identity::findOutsideParameters(text, "::", true);  // an overload's types never split it (DS-455)
  if (cut != std::string::npos) return cut;
  // a package scope steps out of that package: its own trailing @ is not looked at (read in place, no copy)
  const std::size_t end = !text.empty() && text.back() == '@' ? text.size() - 1 : text.size();
  std::size_t at = std::string::npos;
  int depth = 0;
  for (std::size_t i = 0; i < end; ++i) {
    const char c = text[i];
    if (c == '(') ++depth;
    if (c == ')' && depth > 0) --depth;
    if (depth == 0 && c == '@') at = i;
  }
  return at == std::string::npos ? 0 : at + 1;
}

Scope Scope::outer() const { return Scope(outerOf(text_)); }

Scope Scope::package() const { return Scope(std::string(packageOf(text_))); }

std::string_view Scope::packageOf(const std::string& text) {
  const auto at = Identity::findOutsideParameters(text, "@", true);
  return at == std::string::npos ? std::string_view() : std::string_view(text).substr(0, at + 1);
}

Identity Scope::box() const { return Identity(!text_.empty() && text_.back() == '@' ? text_.substr(0, text_.size() - 1) : text_); }

bool Scope::isSystem() const { return !text_.empty() && text_.back() == '@' && text_.find('@') == text_.size() - 1; }

// ---- ArtefactName -----------------------------------------------------------------------------

int ArtefactName::numberParts(const std::string& text, std::size_t* lastDash) {
  // one pass over the parts between dashes, no copy: letter parts first, then number parts (DS-335)
  int letters = 0;
  int numbers = 0;
  // spec:ID names the artefact of another spec (REQ-00907-1): its parts are read after the spec's name, a name of no
  // capital and no second colon (a module's :: is no spec)
  std::size_t start = 0;
  const std::size_t colon = text.find(':');
  if (colon != std::string::npos && colon > 0 && colon + 1 < text.size() && text[colon + 1] != ':' &&
      text.find(':', colon + 1) == std::string::npos) {
    for (std::size_t k = 0; k < colon; ++k)
      if (text[k] >= 'A' && text[k] <= 'Z') return -1;
    start = colon + 1;
  }
  for (std::size_t i = start; i <= text.size(); ++i) {
    if (i < text.size() && text[i] != '-') continue;
    if (i == start) return -1;  // an empty part: a dash that leads, trails or doubles
    bool upper = true;
    bool digit = true;
    for (std::size_t k = start; k < i; ++k) {
      upper = upper && text[k] >= 'A' && text[k] <= 'Z';
      digit = digit && text[k] >= '0' && text[k] <= '9';
    }
    if (upper && numbers == 0) {
      ++letters;
    } else if (digit && letters > 0) {
      ++numbers;
    } else {
      return -1;
    }
    if (i < text.size() && lastDash) *lastDash = i;
    start = i + 1;
  }
  return numbers;
}

bool ArtefactName::writtenWithRevision(const std::string& text) { return numberParts(text, nullptr) == 2; }

bool ArtefactName::writtenBare(const std::string& text) { return numberParts(text, nullptr) == 1; }

ArtefactName::ArtefactName(std::string text) : text_(std::move(text)) {}

bool ArtefactName::matches(const std::string& text) { return writtenBare(text) || writtenWithRevision(text); }

bool ArtefactName::hasRevision() const { return writtenWithRevision(text_); }

ArtefactName ArtefactName::withoutRevision() const { return ArtefactName(std::string(stemOf(text_))); }

std::string_view ArtefactName::stemOf(const std::string& text) {
  std::size_t lastDash = 0;
  return numberParts(text, &lastDash) == 2 ? std::string_view(text).substr(0, lastDash) : std::string_view(text);
}

}  // namespace model
}  // namespace ds
}  // namespace drift
