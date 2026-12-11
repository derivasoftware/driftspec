#ifndef DRIFTSPEC_FORMAT_REPORTPAGE_HPP
#define DRIFTSPEC_FORMAT_REPORTPAGE_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/core/emit/Sink.hpp"
#include "drift/core/format/Format.hpp"
#include "drift/core/scene/SceneDocument.hpp"

namespace drift {
namespace ds {
namespace format {

/// The report of a workspace as one self-contained page that reads top to bottom and prints (ds render -f report,
/// DS-197): every requirement, constraint and use case as a tree, each with what realises it, what verifies it and the
/// diagrams that show it, then every diagram drawn, each with the requirements it shows. It is written from the scene
/// and the drawings render makes (options.drawings, every diagram in svg); options.css carries the look, the viewer's
/// stylesheet first. FormatFactory names it.
class ReportPage : public drift::core::format::IFormat<drift::core::scene::SceneDocument> {
 public:
  std::string name() const override;
  std::string write(const drift::core::scene::SceneDocument& document, const drift::core::format::FormatOptions& options,
                    drift::core::emit::ISink& out_sink) const override;

 private:
  /// One requirement as an article, left open: the ones under it go inside before it closes (DS-270).
  static std::string requirement(const drift::core::scene::SceneDocument& document, const drift::core::scene::Requirement& r,
                                 const std::map<std::string, std::set<std::string>>& shown);
  /// Every requirement, constraint and use case in the report's order (RequirementOrder), each inside the one it refines.
  static std::string requirements(const drift::core::scene::SceneDocument& document,
                                  const std::map<std::string, std::set<std::string>>& shown);
  /// One diagram as a figure: its drawing and the requirements it shows.
  static std::string figure(const drift::core::scene::DiagramView& d, const std::string& drawing, const std::set<std::string>& shows);
  /// The page's own layout, over the viewer's colours and fonts: the look it is handed stays the viewer's.
  static const std::string& layout();
  /// Text as HTML holds it.
  static std::string escape(const std::string& text);
  /// An identity as an anchor holds it, each identity its own.
  static std::string anchor(const std::string& prefix, const std::string& id);
  /// A drawing without the stylesheets the page already carries: each distinct one is kept once, where first met.
  static std::string unrepeated(const std::string& drawing, std::set<std::string>& seen);
};

}  // namespace format
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_FORMAT_REPORTPAGE_HPP
