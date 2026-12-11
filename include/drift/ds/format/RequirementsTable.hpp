#ifndef DRIFTSPEC_FORMAT_REQUIREMENTSTABLE_HPP
#define DRIFTSPEC_FORMAT_REQUIREMENTSTABLE_HPP

#include <string>
#include <vector>

#include "drift/core/emit/Sink.hpp"
#include "drift/core/format/Format.hpp"
#include "drift/core/scene/SceneDocument.hpp"

namespace drift {
namespace ds {
namespace format {

/// The requirements of a selection as a Markdown table (DS-195, ds render -f md): a header row, its delimiter row, then
/// one row per RequirementRows row, as GitHub-flavoured Markdown writes a table: a | inside a cell escaped as \|, a line
/// break as <br>. A list of identities is one cell, joined by "; ". The selection is options.focus.
class RequirementsTable : public drift::core::format::IFormat<drift::core::scene::SceneDocument> {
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

#endif  // DRIFTSPEC_FORMAT_REQUIREMENTSTABLE_HPP
