#ifndef DRIFTSPEC_API_LINESTEP_HPP
#define DRIFTSPEC_API_LINESTEP_HPP

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/core/emit/Sink.hpp"
#include "drift/core/viewer/DeltaOverlay.hpp"
#include "drift/ds/api/Tick.hpp"
#include "drift/ds/api/Touched.hpp"
#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace api {

/// One step of a design's line (DS-1153, REQ-01605-1): what an MR changed between the version before and its own, as
/// the viewer's Delta tab reads it. Every element it changed, by kind of change, each change with its fields before
/// and after; the boxes each side touched, the most touched first, drawn by ds with the rows marked; and driftcore's
/// overlay of the step, for the marks over the whole design. It reads the two versions only while it is made.
class LineStep {
 public:
  /// The step from `before` to `after`, whose overlay is `overlay`.
  LineStep(const model::Metamodel& metamodel, const Workspace& before, const Workspace& after,
           const drift::core::viewer::DeltaOverlay& overlay, const std::vector<std::string>& boxKinds);
  /// How many elements each kind of change marks (added, changed, moved, renamed, revised, merged, removed).
  const std::map<std::string, std::int64_t>& counts() const noexcept { return counts_; }
  /// The step as one JSON record, the tick's revision, title, author, date and MR beside what it changed.
  std::string json(const Tick& tick) const;

  static constexpr std::size_t kListed = 600;  ///< elements listed; the rest are counted
  static constexpr std::size_t kDrawn = 8;     ///< boxes drawn per side, the most touched first
  static constexpr int kWidth = 1100;          ///< the drawings' width

 private:
  /// The box an entity is drawn in: itself when it is one, else the nearest one above it; "" when none holds it.
  std::string boxOf(const model::Model& model, const std::string& key) const;
  /// A field of an entity as the panel shows it: its own fields, and its parent, name, kind and flags beside them.
  std::string valueOf(const model::Model& model, const std::string& key, const std::string& field, bool& out_found) const;
  /// One element changed, written into the sink: its change, kind and key, what it was, and its fields before -> after.
  void item(const drift::core::viewer::Mark& mark, drift::core::emit::ISink& sink) const;
  /// One side's boxes, the most touched first, their marks and their drawing.
  void side(const std::string& name, drift::core::emit::ISink& sink) const;
  /// A change's one-letter code (a, c, m, n, v, x, r), "?" after it when the pair waits for a person.
  static std::string codeOf(const drift::core::viewer::Mark& mark);

  const model::Metamodel& metamodel_;
  const Workspace& before_;
  const Workspace& after_;
  const drift::core::viewer::DeltaOverlay& overlay_;
  std::set<std::string> boxKinds_;
  std::map<std::string, std::int64_t> counts_;
  std::map<std::string, std::map<std::string, Touched>> sides_;  ///< "before" and "after": box -> what it touched
  std::map<std::string, std::string> drawn_;                     ///< "before" and "after": the svg of their boxes
  std::map<std::string, std::vector<std::string>> shown_;        ///< "before" and "after": the boxes drawn
  std::size_t entitiesBefore_ = 0;
  std::size_t entitiesAfter_ = 0;
};

}  // namespace api
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_API_LINESTEP_HPP
