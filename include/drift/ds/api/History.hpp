#ifndef DRIFTSPEC_API_HISTORY_HPP
#define DRIFTSPEC_API_HISTORY_HPP

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "drift/core/delta/Ladder.hpp"
#include "drift/core/delta/Timeline.hpp"
#include "drift/core/exec/IExecutor.hpp"
#include "drift/ds/api/LeftOut.hpp"
#include "drift/ds/api/Tick.hpp"
#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/export/ILearntHints.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace drift {
namespace ds {
namespace api {

/// A design's history (DS-1082, REQ-01510-1): its versions, oldest first, each checked as a workspace is and written as
/// facts, appended to driftcore's timeline, which matches each with the one before by the ladder and ds's hints, so a
/// renamed or revised element is one element across the versions. A version that does not read (a syntax error) is
/// left out, and one equal to the last adds no step. It gives the boxes' lives (driftcore's Lives, ds's box kinds:
/// package, module, class, enum, interface, dataclass) and one tick per step: its revision, title, author, date and
/// what the step did to the boxes, counted. It owns its executor, so it is not copied.
class History {
 public:
  explicit History(const model::Metamodel& metamodel, std::size_t jobs = 1);

  /// The next version, its files read from `specs`, the folders they come from, its own first; whether it is left out:
  /// it holds no .ds file, does not read (why() says how), or equals the last. No when it adds a step.
  LeftOut add(const std::string& revision, const std::string& title, const std::string& author, const std::string& date, const Files& files,
              const std::vector<std::string>& specs);
  std::uint32_t steps() const noexcept { return timeline_.steps(); }
  /// The last version added that read; empty before one did.
  const Files& last() const noexcept { return last_; }
  /// Why the last version handed did not read: its first syntax finding; "" when it read.
  const std::string& why() const noexcept { return why_; }
  /// The boxes' lives as JSON (driftcore's Lives::write).
  std::string lives() const;
  /// The whole as one JSON record: lives, and ticks (revision, title, author, date, counts), one per step.
  std::string json() const;
  /// The kinds ds draws as boxes: those of the structure another kind of the structure may be declared inside, and the
  /// enum, a card in the viewer.
  std::vector<std::string> boxKinds() const;

 private:
  const model::Metamodel& metamodel_;
  std::size_t jobs_;
  std::unique_ptr<drift::core::exec::IExecutor> executor_;
  std::unique_ptr<exporter::ILearntHints> hints_;
  drift::core::delta::Ladder ladder_;
  drift::core::delta::Timeline timeline_;
  std::vector<Tick> ticks_;
  Files last_;
  std::string why_;
};

}  // namespace api
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_API_HISTORY_HPP
