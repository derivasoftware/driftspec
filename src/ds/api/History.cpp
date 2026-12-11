#include "drift/ds/api/History.hpp"

#include <map>
#include <set>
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

LeftOut History::add(const std::string& revision, const std::string& title, const std::string& author, const std::string& date,
                     const Files& files, const std::vector<std::string>& specs) {
  why_.clear();
  if (files.empty()) return LeftOut::NoFiles;
  const Workspace workspace =
      Workspace::madeFor(metamodel_, files, Output::Model, "", jobs_, specs.empty() ? "" : specs.front(), "", specs);
  for (const auto& finding : workspace.model().findings())
    if (finding.code == "E-SYNTAX") {
      why_ = finding.message;
      return LeftOut::Unread;
    }
  hints_->add(workspace.model());
  drift::core::facts::FactBase facts;
  exporter::FactsExport(metamodel_).fill(workspace.model(), specs, facts);
  if (!timeline_.append(revision, std::move(facts))) return LeftOut::Same;
  ticks_.push_back({revision, title, author, date});
  last_ = files;
  return LeftOut::No;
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

std::vector<std::string> History::boxKinds() const {
  // a box: a kind of the structure another kind of the structure may be declared inside, as the metamodel says, and
  // the enum, which holds its values as a field but the viewer draws as a card, as it draws a class
  std::set<model::Kind> holders;
  for (const model::KindSpec& spec : metamodel_.kinds())
    if (spec.category == model::Category::Structure) holders.insert(spec.parents.begin(), spec.parents.end());
  std::vector<std::string> out;
  for (const model::KindSpec& spec : metamodel_.kinds())
    if (spec.category == model::Category::Structure && (holders.count(spec.kind) || spec.kind == model::Kind::Enum))
      out.push_back(metamodel_.nameOf(spec.kind));
  return out;
}

}  // namespace api
}  // namespace ds
}  // namespace drift
