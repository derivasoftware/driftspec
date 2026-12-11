#include "drift/ds/api/History.hpp"

#include <map>
#include <utility>

#include "drift/core/delta/Lives.hpp"
#include "drift/core/emit/JsonSink.hpp"
#include "drift/core/exec/ExecutorFactory.hpp"
#include "drift/core/facts/FactBase.hpp"
#include "drift/ds/export/FactsExport.hpp"
#include "drift/ds/export/HintsFactory.hpp"

namespace drift {
namespace ds {
namespace api {

History::History(const model::Metamodel& metamodel, std::size_t jobs)
    : metamodel_(metamodel),
      jobs_(jobs),
      executor_(drift::core::exec::ExecutorFactory::of(jobs)),
      hints_(exporter::HintsFactory::of()),
      ladder_(*executor_, hints_->asked()),
      timeline_(ladder_) {}

bool History::add(const std::string& revision, const std::string& title, const std::string& author, const std::string& date,
                  const Files& files, const std::vector<std::string>& specs) {
  if (files.empty()) return false;
  const Workspace workspace =
      Workspace::madeFor(metamodel_, files, Output::Model, "", jobs_, specs.empty() ? "" : specs.front(), "", specs);
  for (const auto& finding : workspace.model().findings())
    if (finding.code == "E-SYNTAX") return false;  // a version that does not read is left out
  hints_->add(workspace.model());
  drift::core::facts::FactBase facts;
  exporter::FactsExport(metamodel_).fill(workspace.model(), specs, facts);
  if (!timeline_.append(revision, std::move(facts))) return false;
  ticks_.push_back({revision, title, author, date});
  last_ = files;
  return true;
}

std::string History::lives() const {
  drift::core::emit::JsonSink sink(false);
  timeline_.lives(boxKinds()).write(sink);
  return sink.result();
}

std::string History::json() const {
  const drift::core::delta::Lives lives = timeline_.lives(boxKinds());
  drift::core::emit::JsonSink sink(false);
  sink.beginRecord();  // fields in byte order
  sink.field("lives");
  lives.write(sink);
  sink.field("ticks").beginList();
  for (std::uint32_t step = 0; step < ticks_.size(); ++step) {
    const Tick& tick = ticks_[step];
    std::map<std::string, std::int64_t> counts;  // what the step did to the boxes, by name: in byte order
    for (const auto& touch : lives.touched(step)) ++counts[std::string(drift::core::delta::Lives::nameOf(touch.second))];
    sink.beginRecord();
    sink.field("author").value(tick.author);
    sink.field("counts").beginRecord();
    for (const auto& [name, count] : counts) sink.field(name).integer(count);
    sink.endRecord();
    sink.field("date").value(tick.date);
    sink.field("revision").value(tick.revision);
    sink.field("title").value(tick.title);
    sink.endRecord();
  }
  sink.endList();
  sink.endRecord();
  return sink.result();
}

const std::vector<std::string>& History::boxKinds() {
  static const std::vector<std::string> kinds = {"package", "module", "class", "enum", "interface", "dataclass"};
  return kinds;
}

}  // namespace api
}  // namespace ds
}  // namespace drift
