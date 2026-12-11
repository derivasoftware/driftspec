#ifndef DRIFTSPEC_FORMAT_REQUIREMENTSCSV_HPP
#define DRIFTSPEC_FORMAT_REQUIREMENTSCSV_HPP

#include <string>
#include <vector>

#include "drift/core/emit/Sink.hpp"
#include "drift/core/format/Format.hpp"
#include "drift/core/scene/SceneDocument.hpp"

namespace drift {
namespace ds {
namespace format {

/// The requirements of a selection as CSV (DS-195, ds render -f csv): a header, then one record per row RequirementRows
/// gives, as RFC 4180 writes them: comma-separated, each line ended by CRLF, a field holding a comma, a quote or a line
/// break quoted, its quotes doubled. A list of identities is one field, joined by "; ". The selection is options.focus.
class RequirementsCsv : public drift::core::format::IFormat<drift::core::scene::SceneDocument> {
 public:
  std::string name() const override;
  std::string write(const drift::core::scene::SceneDocument& document, const drift::core::format::FormatOptions& options,
                    drift::core::emit::ISink& out_sink) const override;

 private:
  /// One field as the format holds it.
  static std::string field(const std::string& text);
  /// Identities as one field.
  static std::string joined(const std::vector<std::string>& ids);
};

}  // namespace format
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_FORMAT_REQUIREMENTSCSV_HPP
