#ifndef DRIFTSPEC_API_HISTORY_HPP
#define DRIFTSPEC_API_HISTORY_HPP

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "drift/core/delta/Ladder.hpp"
#include "drift/core/delta/Print.hpp"
#include "drift/core/delta/Timeline.hpp"
#include "drift/core/exec/IExecutor.hpp"
#include "drift/ds/api/LeftOut.hpp"
#include "drift/ds/api/LineEntry.hpp"
#include "drift/ds/api/Tick.hpp"
#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/api/WrittenVerdict.hpp"
#include "drift/ds/export/ILearntHints.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace drift {
namespace ds {
namespace api {

/// A design's history (DS-1082, REQ-01510-1): its versions, oldest first, each checked as a workspace is and written as
/// facts, appended to driftcore's timeline, which matches each with the one before by the ladder and ds's hints, so a
/// renamed or revised element is one element across the versions. A version that does not read (a syntax error) is
/// left out, unless it reads without the constructs the grammar has retired (parse::Retired, DS-1154): then it is a
/// step marked so. One equal to the last adds no step. It gives the boxes' lives (driftcore's Lives, ds's box kinds:
/// package, module, class, enum, interface, dataclass) and one tick per step: its revision, title, author, date and
/// what the step did to the boxes, counted. It owns its executor, so it is not copied.
class History {
 public:
  /// With `line`, each step also keeps what the viewer's Delta tab reads of it (DS-1153): its LineStep, made while
  /// the version before is at hand, and a version that does not read is kept as a gap. Without it, nothing more is
  /// kept than the timeline and the ticks.
  explicit History(const model::Metamodel& metamodel, std::size_t jobs = 1, bool line = false);

  /// The next version, its files read from `specs`, the folders they come from, its own first; whether it is left out:
  /// it holds no .ds file, does not read (why() says how), or equals the last. No when it adds a step.
  LeftOut add(const std::string& revision, const std::string& title, const std::string& author, const std::string& date, const Files& files,
              const std::vector<std::string>& specs, std::int64_t mr = 0, const std::string& about = "");
  std::uint32_t steps() const noexcept { return timeline_.steps(); }
  /// The last version added that read; empty before one did.
  const Files& last() const noexcept { return last_; }
  /// Why the last version handed did not read: its first syntax finding; "" when it read.
  const std::string& why() const noexcept { return why_; }
  /// How the last version handed read when it read without a retired construct: "without extern (DS-18)"; "" when it
  /// read as written or did not read.
  const std::string& read() const noexcept { return read_; }
  /// The boxes' lives as JSON (driftcore's Lives::write).
  std::string lives() const;
  /// The whole as one JSON record: lives, and ticks (revision, title, author, date, counts), one per step.
  std::string json() const;
  /// The line's index as one JSON record (DS-1153): the boxes' lives and one entry per version, oldest first, each
  /// its tick, its MR and, for a step, its counts by kind of change and the entities before and after, or for a
  /// version that does not read, why. Empty entries without `line`.
  std::string lineIndex() const;
  /// Each step's record as one JSON record (LineStep::json), oldest first; none without `line`.
  const std::vector<std::string>& lineSteps() const noexcept { return lineSteps_; }
  /// The kinds ds draws as boxes: those of the structure another kind of the structure may be declared inside, and the
  /// enum, a card in the viewer.
  std::vector<std::string> boxKinds() const;

 private:
  /// The first syntax finding of a workspace's model; "" when it read.
  static std::string syntaxOf(const Workspace& workspace);
  /// The version's files read as a workspace: the spare one reloaded when there is one, so that a file whose text is
  /// unchanged is not parsed again (DS-1247); made new the first time.
  std::unique_ptr<Workspace> readOf(const Files& files, const std::vector<std::string>& specs);
  /// Whether a file a retired construct was taken out of gives E-SYNTAX as written, those files alone parsed and nothing
  /// more. When the version without the constructs reads, its other files read too, so this says whether the version
  /// as written reads (DS-1248).
  bool writtenFails(const Files& written, const Files& without);
  /// A read version appended: a step, or Same when it equals the last.
  LeftOut append(Tick tick, const Files& files, const std::vector<std::string>& specs, std::unique_ptr<Workspace> read);
  const model::Metamodel& metamodel_;
  std::size_t jobs_;
  std::unique_ptr<drift::core::exec::IExecutor> executor_;
  std::unique_ptr<exporter::ILearntHints> hints_;
  drift::core::delta::Ladder ladder_;
  drift::core::delta::Timeline timeline_;
  std::vector<Tick> ticks_;
  bool line_ = false;
  std::unique_ptr<Workspace> before_;  ///< the version before, with `line`: what the next step is read against
  /// every version's models keep their names here, once: a name the next version reads again is not kept again (DS-1322)
  std::shared_ptr<model::Names> names_ = std::make_shared<model::Names>();
  std::unique_ptr<Workspace> spare_;  ///< a workspace read before and no longer held: the next version is read over it
  std::unique_ptr<drift::core::facts::FactBase> beforeFacts_;   ///< the version before as facts (DS-1246, DS-1280)
  std::unique_ptr<drift::core::delta::LadderSide> beforeSide_;  ///< the version before as the ladder reads it (DS-1280)
  std::unique_ptr<drift::core::delta::Print> beforePrint_;      ///< with `line`: the version before printed (DS-1246)
  std::vector<LineEntry> entries_;
  std::vector<std::string> lineSteps_;
  Files last_;
  std::map<std::string, WrittenVerdict> verdicts_;  // the last version's: a file written the same is not parsed again (DS-1248)
  std::string why_;
  std::string read_;
};

}  // namespace api
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_API_HISTORY_HPP
