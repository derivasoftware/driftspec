#include "drift/ds/format/RequirementsTable.hpp"

#include "drift/ds/format/RequirementRows.hpp"

namespace drift {
namespace ds {
namespace format {

std::string RequirementsTable::name() const { return "md"; }

// a cell of a GitHub-flavoured table: a | escaped, a line break as <br>, a carriage return dropped
std::string RequirementsTable::field(const std::string& text) {
  std::string out;
  for (const char c : text) {
    if (c == '|')
      out += "\\|";
    else if (c == '\n')
      out += "<br>";
    else if (c != '\r')
      out += c;
  }
  return out;
}

std::string RequirementsTable::joined(const std::vector<std::string>& ids) {
  std::string out;
  for (const auto& id : ids) out += (out.empty() ? "" : "; ") + id;
  return field(out);
}

std::string RequirementsTable::write(const drift::core::scene::SceneDocument& document, const drift::core::format::FormatOptions& options,
                                     drift::core::emit::ISink&) const {
  std::string out =
      "| id | kind | title | status | refines | realised by | verified by |\n"
      "| --- | --- | --- | --- | --- | --- | --- |\n";
  for (const RequirementRow& row : RequirementRows::of(document, options.focus))
    out += "| " + field(row.id) + " | " + field(row.kind) + " | " + field(row.title) + " | " + field(row.status) + " | " +
           field(row.refines) + " | " + joined(row.realisedBy) + " | " + joined(row.verifiedBy) + " |\n";
  return out;
}

}  // namespace format
}  // namespace ds
}  // namespace drift
