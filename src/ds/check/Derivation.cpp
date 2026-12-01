#include <algorithm>
#include <cctype>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <vector>

#include "Shared.hpp"
#include "drift/ds/check/Evaluator.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace check {

namespace {

// languages a design names often: the five argos reads first, then the others. A name one letter off one of them is
// taken for a misspelling of it; any other well-formed name is a language ds does not read yet, which is no finding
// (DS-584)
const std::vector<std::string>& wellKnownLanguages() {
  static const std::vector<std::string> kNames{"cpp",     "c",      "python",  "typescript", "lua",    "javascript", "go",     "rust",
                                               "java",    "kotlin", "swift",   "csharp",     "erlang", "elixir",     "prolog", "haskell",
                                               "ocaml",   "scala",  "ruby",    "perl",       "php",    "fortran",    "cobol",  "ada",
                                               "zig",     "julia",  "sql",     "bash",       "shell",  "dart",       "lisp",   "scheme",
                                               "clojure", "matlab", "verilog", "vhdl",       "objc",   "fsharp",     "nim",    "crystal"};
  return kNames;
}

// a language's name is one lowercase word: letters, then letters, digits or + # . _ - (c++, objective-c, python3)
bool wellFormedLanguage(const std::string& name) {
  if (name.empty() || !std::islower(static_cast<unsigned char>(name.front()))) return false;
  return std::all_of(name.begin(), name.end(), [](char ch) {
    const auto c = static_cast<unsigned char>(ch);
    return std::islower(c) || std::isdigit(c) || ch == '+' || ch == '#' || ch == '.' || ch == '_' || ch == '-';
  });
}

// one letter added, dropped, changed, or two neighbours swapped
bool oneEditApart(const std::string& a, const std::string& b) {
  if (a == b) return false;
  if (a.size() == b.size()) {
    std::vector<std::size_t> differ;
    for (std::size_t i = 0; i < a.size(); ++i)
      if (a[i] != b[i]) differ.push_back(i);
    if (differ.size() == 1) return true;
    return differ.size() == 2 && differ[1] == differ[0] + 1 && a[differ[0]] == b[differ[1]] && a[differ[1]] == b[differ[0]];
  }
  const std::string& longer = a.size() > b.size() ? a : b;
  const std::string& shorter = a.size() > b.size() ? b : a;
  if (longer.size() != shorter.size() + 1) return false;
  std::size_t i = 0;
  while (i < shorter.size() && shorter[i] == longer[i]) ++i;
  return shorter.compare(i, std::string::npos, longer, i + 1, std::string::npos) == 0;
}

}  // namespace

std::string Derivation::unknownLanguage(const std::string& name) {
  if (!wellFormedLanguage(name)) return "which is no language's name: write it as one lowercase word, such as go, erlang or c++";
  std::string stem = name;  // a version written after the name is no misspelling: python3, cpp17
  while (stem.size() > 1 && std::isdigit(static_cast<unsigned char>(stem.back()))) stem.pop_back();
  const auto& known = wellKnownLanguages();
  if (std::find(known.begin(), known.end(), stem) != known.end()) return "";
  if (stem.size() < 3) return "";  // c, d, go, r: one letter off is another language, not a misspelling
  for (const auto& k : known) {
    if (k.size() >= 3 && oneEditApart(stem, k)) return "which looks like a misspelling of " + k;
  }
  return "";
}

std::string Derivation::name() const { return "derivation"; }

std::vector<std::string> Derivation::needs() const {
  // the members and boxes the linker settled; nothing it derives is read by the steps before it
  return {"linker"};
}

Derivation::Derivation(Context& context) : context_(&context), model_(&context.model()), resolver_(&context.resolver()) {}

std::vector<drift::core::finding::Finding> Derivation::run() {
  classify();
  fillLanguages();
  return context_->take();
}

// abstract / value and the operator families are derived, never written (R14, R17)
void Derivation::classify() {
  std::vector<std::string> classes;
  for (const auto& pair : model_->entities()) {
    if (pair.second.kind == model::Kind::Class && !pair.second.expected) classes.push_back(pair.first);
  }
  for (const auto& id : classes) {
    int methods = 0, abstractMethods = 0, attributes = 0;
    // what the class declares, by the index of each scope's members: no pass over the model per class (DS-375)
    for (const auto& member : model_->index().members(id)) {
      const model::Entity& m = *model_->find(member);
      // a constructor, a destructor and a static method are no part of the contract (DS-143)
      if (m.kind == model::Kind::Method && !m.has("constructor") && !m.has("destructor") && !m.has("static")) {
        ++methods;
        if (m.has("abstract")) ++abstractMethods;
      } else if (m.kind == model::Kind::Attribute && !m.has("static")) {
        ++attributes;
      }
    }
    const model::Entity* cls = model_->find(id);
    std::vector<std::string> stereotypes;
    if (cls->has("dataclass")) stereotypes.push_back("value");
    if (abstractMethods > 0) stereotypes.push_back("abstract");  // all of them or some: an abstract class (DS-301)
    const auto ops = cls->fields.find("operators");
    if (ops != cls->fields.end()) {
      for (const auto& item : splitTrimmed(ops->second, ',')) {
        if (item == "==" || item == "!=") {
          if (std::find(stereotypes.begin(), stereotypes.end(), "equatable") == stereotypes.end()) stereotypes.push_back("equatable");
        } else if (item == "ordered") {
          stereotypes.push_back("ordered");
        } else if (item == "hash") {
          stereotypes.push_back("hashable");
        } else if (item == "print") {
          stereotypes.push_back("printable");
        }
      }
    }
    if (!stereotypes.empty()) model_->annotate(id, "stereotypes", join(stereotypes, ", "));
  }
}

// A package or a module says what its code is written in, or holds the language of the box around
// it: the field is filled down, so a reader of the model finds it on every package and module. Any
// language may be said (DS-584); a name that is none, a misspelling of a known one, or two at once
// (two declarations of a reopened box), is a finding.
void Derivation::fillLanguages() {
  std::map<std::string, std::string> parent;
  model_->index().visitOfKind("contains", [&](const model::Relation& r) {  // read in place (DS-735)
    const model::Entity* from = model_->find(r.from);
    const model::Entity* to = model_->find(r.to);
    if (from && to && (to->kind == model::Kind::Package || to->kind == model::Kind::Module)) parent[r.to] = r.from;
  });
  std::vector<std::string> boxes;
  for (const auto& pair : model_->entities())
    if (pair.second.kind == model::Kind::Package || pair.second.kind == model::Kind::Module) boxes.push_back(pair.first);
  std::map<std::string, std::string> own;
  for (const auto& id : boxes) {
    const model::Entity& e = *model_->find(id);
    const auto written = e.fields.find("language");
    if (written == e.fields.end() || written->second.empty()) continue;
    std::set<std::string> said;
    for (const auto& item : splitTrimmed(written->second, ',')) said.insert(item);
    const std::string first = *said.begin();
    if (said.size() > 1) {
      context_->report(context_->metamodel().finding(model::Code::W_LANGUAGE_UNKNOWN,
                                                     e.id + " says two languages (" + written->second + "): one box, one language",
                                                     e.location, e.id));
    } else if (const std::string why = unknownLanguage(first); !why.empty()) {
      context_->report(context_->metamodel().finding(model::Code::W_LANGUAGE_UNKNOWN, e.id + " is written in '" + first + "', " + why,
                                                     e.location, e.id));
    }
    own[e.id] = first;
  }
  for (const auto& id : boxes) {
    std::set<std::string> seen;
    for (std::string at = id; !at.empty() && seen.insert(at).second; at = parent.count(at) ? parent.at(at) : "") {
      const auto it = own.find(at);
      if (it == own.end()) continue;
      model_->annotate(id, "language", it->second);
      break;
    }
  }
}

}  // namespace check
}  // namespace ds
}  // namespace drift
