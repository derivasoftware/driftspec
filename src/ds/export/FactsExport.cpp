#include "drift/ds/export/FactsExport.hpp"

#include <algorithm>
#include <charconv>
#include <deque>
#include <filesystem>
#include <map>
#include <string_view>
#include <tuple>
#include <unordered_map>

#include "drift/core/facts/Containment.hpp"
#include "drift/core/facts/Frame.hpp"

namespace drift {
namespace ds {
namespace exporter {

using drift::core::facts::Containment;
using drift::core::facts::FactBase;
using drift::core::facts::FieldClass;
using drift::core::facts::Perspective;

drift::core::facts::Perspective FactsExport::perspective(model::Category category) {
  switch (category) {
    case model::Category::Behaviour:
      return Perspective::Dynamic;
    case model::Category::Logic:
      return Perspective::Logic;
    case model::Category::View:
      return Perspective::View;
    default:  // structure and artefacts: what the design is made of and what it answers to
      return Perspective::Static;
  }
}

drift::core::facts::FieldClass FactsExport::classOf(model::Kind kind, const std::string& key) const {
  const model::FieldSpec* spec = metamodel_.fieldOf(kind, key);
  if (spec == nullptr) return FieldClass::Semantic;  // one the binder sets that no kind declares (a message's argc)
  if (spec->source == model::FieldSource::Derived) return FieldClass::Derived;
  return spec->type == model::FieldType::Text ? FieldClass::Prose : FieldClass::Semantic;
}

std::string FactsExport::relative(const std::string& file, const std::vector<std::string>& roots) {
  // a place is said inside its workspace's folder, so one version read under two paths is one version (DS-1155)
  if (file.empty()) return file;
  const std::filesystem::path at = std::filesystem::absolute(std::filesystem::path(file)).lexically_normal();
  for (const std::string& root : roots) {
    if (root.empty()) continue;
    const std::filesystem::path folder = std::filesystem::absolute(std::filesystem::path(root)).lexically_normal();
    const std::filesystem::path inside = at.lexically_relative(folder);
    if (!inside.empty() && *inside.begin() != ".." && *inside.begin() != ".") return inside.generic_string();
  }
  return file;  // under no folder given: as it was read
}

std::string FactsExport::place(const drift::core::finding::Location& location, const std::string& file) {
  std::string out_text;
  place(location, file, out_text);
  return out_text;
}

bool FactsExport::place(const drift::core::finding::Location& location, const std::string& file, std::string& out_text) {
  out_text.clear();
  if (location.file.empty()) return false;
  char digits[16];
  out_text += file;
  out_text += ':';
  out_text.append(digits, std::to_chars(digits, digits + sizeof digits, location.line).ptr);
  out_text += ':';
  out_text.append(digits, std::to_chars(digits, digits + sizeof digits, location.column).ptr);
  return true;
}

void FactsExport::declare(FactBase& out_facts) const {
  for (const model::KindSpec& k : metamodel_.kinds()) {
    const std::string& kind = metamodel_.nameOf(k.kind);
    out_facts.kind(kind, perspective(k.category), k.ordered ? Containment::Ordered : Containment::Keyed);
    out_facts.field(kind, "@name", FieldClass::Semantic);
    out_facts.field(kind, "@flags", FieldClass::Semantic);
    out_facts.field(kind, "@expected", FieldClass::Semantic);
    out_facts.field(kind, "@location", FieldClass::Cosmetic);
    for (const model::FieldSpec& f : k.fields) {
      if (f.name.empty() || f.name.back() == '*') continue;  // a family: declared with each key it matches, as met
      out_facts.field(kind, f.name, classOf(k.kind, f.name));
    }
  }
  for (const model::RelationSpec& r : metamodel_.relations()) out_facts.relationKind(r.kind, r.derived);
  out_facts.relationKind(kCaptures, false);  // a contains that is a capture, @contains: no containment (DS-1205)
}

void FactsExport::fill(const model::Model& model, const std::vector<std::string>& roots, FactBase& out_facts) const {
  fill(model, roots, out_facts, metamodel_.version());
}

void FactsExport::fill(const model::Model& model, const std::vector<std::string>& roots, FactBase& out_facts,
                       const std::string& engine) const {
  declare(out_facts);
  // the order written, so an ordered kind's children come in it: by file and place, what was never written last. Each
  // file is ranked once, so a comparison is three integers, not a file name (DS-1056)
  std::map<std::string_view, std::uint32_t> files;
  for (const auto& pair : model.entities())
    if (!pair.second.location.file.empty()) files.emplace(pair.second.location.file, 0);
  std::uint32_t rank = 0;
  for (auto& file : files) file.second = rank++;
  std::unordered_map<std::string_view, std::string> said;  // each file once, as its place is written (DS-1155)
  for (const auto& file : files) said.emplace(file.first, relative(std::string(file.first), roots));
  struct Placed {
    std::uint32_t file;  ///< its rank; past every file when written nowhere
    int line, column;
    const model::Entity* entity;
  };
  std::vector<Placed> entities;
  entities.reserve(model.entities().size());
  for (const auto& pair : model.entities()) {
    const drift::core::finding::Location& at = pair.second.location;
    entities.push_back({at.file.empty() ? rank : files.find(at.file)->second, at.line, at.column, &pair.second});
  }
  std::stable_sort(entities.begin(), entities.end(), [](const Placed& a, const Placed& b) {
    return std::tie(a.file, a.line, a.column) < std::tie(b.file, b.line, b.column);
  });
  // by rows, each looked up once a kind, not once a value: the kind's, its four fixed fields' and each key's (DS-1056)
  struct KindRows {
    std::uint32_t kind = FactBase::none(), name = 0, flags = 0, expected = 0, location = 0;
    std::unordered_map<std::string_view, std::uint32_t> fields;
  };
  std::vector<KindRows> kinds;
  // the keys of the positional fields, which rows.fields views: apart from the rows, which a growing vector may copy,
  // and in a deque, which never moves what it holds
  std::deque<std::string> positions;
  // the field of an item's position, the prefix and its number: a parameter's name, an argument as written (DS-1206)
  const auto positional = [&](KindRows& rows, model::Kind kind, const char* prefix, std::size_t position) {
    std::string key = prefix + std::to_string(position);
    const auto found = rows.fields.find(key);
    if (found != rows.fields.end()) return found->second;
    std::uint32_t field = out_facts.fieldOf(rows.kind, key);
    if (field == FactBase::none()) field = out_facts.field(metamodel_.nameOf(kind), key, drift::core::facts::FieldClass::Restated);
    positions.push_back(std::move(key));
    return rows.fields.emplace(positions.back(), field).first->second;
  };
  std::string text;  // @flags and @location written in one buffer, not a string each
  for (const Placed& placed : entities) {
    const model::Entity* e = placed.entity;
    const auto index = static_cast<std::size_t>(e->kind);
    if (index >= kinds.size()) kinds.resize(index + 1);
    KindRows& rows = kinds[index];
    if (rows.kind == FactBase::none()) {
      rows.kind = out_facts.kindNamed(metamodel_.nameOf(e->kind));
      rows.name = out_facts.fieldOf(rows.kind, "@name");
      rows.flags = out_facts.fieldOf(rows.kind, "@flags");
      rows.expected = out_facts.fieldOf(rows.kind, "@expected");
      rows.location = out_facts.fieldOf(rows.kind, "@location");
    }
    const std::uint32_t row = out_facts.entity(e->id, rows.kind, e->scope);
    out_facts.value(row, rows.name, e->name);
    if (!e->flags.empty()) {
      text.clear();
      for (const std::string& flag : e->flags) {
        if (!text.empty()) text += ',';
        text += flag;
      }
      out_facts.value(row, rows.flags, text);
    }
    if (e->expected) out_facts.value(row, rows.expected, "true");
    if (!e->location.file.empty() && place(e->location, said.find(e->location.file)->second, text))
      out_facts.value(row, rows.location, text);
    for (const auto& [key, value] : e->fields) {
      auto found = rows.fields.find(key);
      if (found == rows.fields.end()) {
        std::uint32_t field = out_facts.fieldOf(rows.kind, key);
        if (field == FactBase::none())  // one the binder sets that the metamodel does not declare
          field = out_facts.field(metamodel_.nameOf(e->kind), key, classOf(e->kind, key));
        found = rows.fields.emplace(key, field).first;
      }
      out_facts.value(row, found->second, value);
    }
    // each parameter's name and each argument as written, one field a position: the joined params and args are text
    // a comma inside brackets cuts wrong, and a reader of the facts alone pairs them as the model does (DS-1206)
    for (std::size_t i = 0; i < e->params.size(); ++i) out_facts.value(row, positional(rows, e->kind, "@param.", i), e->params[i].name);
    for (std::size_t i = 0; i < e->args.size(); ++i) out_facts.value(row, positional(rows, e->kind, "@arg.", i), e->args[i]);
  }
  std::unordered_map<std::string_view, std::uint32_t> relationKinds;  // a row each, looked up once (DS-1056)
  model.index().visitAll([&](const model::Relation& r) {              // read in place, not copied (DS-1056)
    // a capture (@contains, DS-950) is no containment: the model's tree leaves it out, so the facts name it apart
    // (DS-1205), and a reader of the facts alone builds the tree the model has
    const std::string_view written = r.capture ? std::string_view(kCaptures) : std::string_view(r.kind);
    auto found = relationKinds.find(written);
    if (found == relationKinds.end()) {
      std::uint32_t kind = out_facts.relationKindNamed(written);
      if (kind == FactBase::none()) kind = out_facts.relationKind(written, false);
      found = relationKinds.emplace(written, kind).first;
    }
    out_facts.relation(found->second, r.from, r.to, r.multiplicity);
  });
  for (const auto* list : {&model.findings(), &model.coverage()}) {
    for (const drift::core::finding::Finding& f : *list) {
      // its subject, then the other entities it reads (DS-1068), each once: a change to any explains it
      std::vector<std::string_view> bound;
      if (!f.subject.empty()) bound.push_back(f.subject);
      for (const auto& key : f.bound)
        if (std::find(bound.begin(), bound.end(), key) == bound.end()) bound.push_back(key);
      out_facts.finding(f.code, metamodel_.severityOf(f.severity).name, f.subject, bound, f.message,
                        place(f.location, relative(f.location.file, roots)));
    }
  }
  out_facts.frame(
      drift::core::facts::Frame{"driftspec", engine, "", roots});  // the revision is the caller's: ds reads files, not a history
  out_facts.seal();
}

drift::core::rules::FactWords FactsExport::words() {
  drift::core::rules::FactWords out;
  out.contains = "contains";
  out.captures = kCaptures;
  out.calls = "calls";
  out.name = "@name";
  out.flags = "@flags";
  out.expected = "@expected";
  out.location = "@location";
  out.param = "@param.";
  out.arg = "@arg.";
  out.scopeMarks = "@:";
  out.flagSeparator = ',';
  return out;
}

}  // namespace exporter
}  // namespace ds
}  // namespace drift
