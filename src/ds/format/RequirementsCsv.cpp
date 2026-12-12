#include "drift/ds/format/RequirementsCsv.hpp"

#include "drift/ds/format/RequirementRows.hpp"

namespace drift {
namespace ds {
namespace format {

std::string RequirementsCsv::name() const { return "csv"; }

// RFC 4180: a field holding a comma, a quote or a line break is quoted, each quote in it doubled
std::string RequirementsCsv::field(const std::string& text) {
  if (text.find_first_of(",\"\r\n") == std::string::npos) return text;
  std::string out = "\"";
  for (const char c : text) out += c == '"' ? std::string("\"\"") : std::string(1, c);
  return out + "\"";
}

std::string RequirementsCsv::joined(const std::vector<std::string>& ids) {
  std::string out;
  for (const auto& id : ids) out += (out.empty() ? "" : "; ") + id;
  return field(out);
}

std::string RequirementsCsv::write(const drift::core::scene::SceneDocument& document, const drift::core::format::FormatOptions& options,
                                   drift::core::emit::ISink&) const {
  std::string out = "id,kind,title,status,refines,realised by,verified by\r\n";
  for (const RequirementRow& row : RequirementRows::of(document, options.focus))
    out += field(row.id) + "," + field(row.kind) + "," + field(row.title) + "," + field(row.status) + "," + field(row.refines) + "," +
           joined(row.realisedBy) + "," + joined(row.verifiedBy) + "\r\n";
  return out;
}

}  // namespace format
}  // namespace ds
}  // namespace drift
