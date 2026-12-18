#include "drift/ds/api/History.hpp"

#include <map>
#include <optional>
#include <set>
#include <utility>

#include "drift/core/delta/Lives.hpp"
#include "drift/core/emit/JsonSink.hpp"
#include "drift/core/exec/ExecutorFactory.hpp"
#include "drift/core/facts/FactBase.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/api/Api.hpp"
#include "drift/ds/api/LineStep.hpp"
#include "drift/ds/export/FactsExport.hpp"
#include "drift/ds/export/HintsFactory.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/parse/Retired.hpp"

namespace drift {
namespace ds {
namespace api {

History::History(const model::Metamodel& metamodel, std::size_t jobs, bool line)
    : metamodel_(metamodel),
      jobs_(jobs),
      executor_(drift::core::exec::ExecutorFactory::of(jobs)),
      hints_(exporter::HintsFactory::of()),
      ladder_(*executor_, hints_->asked()),
      timeline_(ladder_),
      line_(line) {}

std::string History::syntaxOf(const Workspace& workspace) {
  for (const auto& finding : workspace.model().findings())
    if (finding.code == "E-SYNTAX") return finding.message;
  return "";
}

std::unique_ptr<Workspace> History::readOf(const Files& files, const std::vector<std::string>& specs) {
  // a workspace read before is reloaded, not made again: a file whose text this version shares with the one it held is
  // not parsed again (DS-1247)
  if (!spare_)
    return std::make_unique<Workspace>(
        Workspace::madeFor(metamodel_, files, Output::Model, "", jobs_, specs.empty() ? "" : specs.front(), "", specs, names_));
  std::unique_ptr<Workspace> workspace = std::move(spare_);
  // the fragments of the version read last go with it (DS-1255): with `line` that is the one held as before; else it
  // is this one
  if (before_) workspace->takeFragmentsOf(*before_);
  workspace->reload(files, false);
  return workspace;
}

LeftOut History::add(const std::string& revision, const std::string& title, const std::string& author, const std::string& date,
                     const Files& files, const std::vector<std::string>& specs, std::int64_t mr, const std::string& about) {
  why_.clear();
  read_.clear();
  if (files.empty()) return LeftOut::NoFiles;
  Tick tick{revision, title, author, date, mr, about, ""};
  // a version written in a construct the grammar has since retired is read without it, and marked (DS-1154). Taken out
  // first: such a version is read once, never read whole only to find it does not parse (DS-1248)
  Files without = files;
  std::string marks;
  for (const parse::Retired& retired : parse::Retired::all()) {
    bool took = false;
    for (auto& [path, text] : without) {
      std::string cut = retired.takeOut(text);
      if (cut != text) {
        text = std::move(cut);
        took = true;
      }
    }
    if (took) marks += (marks.empty() ? "" : ", ") + retired.mark();
  }
  // read without them only when the version as written does not read: what was taken out may be no construct at all
  // (prose that only looks like one), and the files it was taken out of alone say so, parsed and nothing more
  if (!marks.empty() && writtenFails(files, without)) {
    std::unique_ptr<Workspace> cut = readOf(without, specs);
    if (syntaxOf(*cut).empty()) {
      tick.read = marks;
      read_ = marks;
      return append(std::move(tick), without, specs, std::move(cut));
    }
    spare_ = std::move(cut);  // still does not read: read as written, over it, for the first syntax error it has
  }
  std::unique_ptr<Workspace> workspace = readOf(files, specs);
  const std::string why = syntaxOf(*workspace);
  if (why.empty()) return append(std::move(tick), files, specs, std::move(workspace));
  spare_ = std::move(workspace);  // read again for the next version
  why_ = why;
  if (line_) entries_.push_back({tick, -1, {}, 0, 0, why_});  // a gap in the chart, said why
  return LeftOut::Unread;
}

bool History::writtenFails(const Files& written, const Files& without) {
  std::map<std::string, WrittenVerdict> kept;              // what this version asks: its files that lost a construct, and theirs only
  std::vector<std::pair<std::string, std::string>> taken;  // those whose text the last version did not hold: parsed
  bool fails = false;
  for (const auto& [path, text] : written) {
    const auto cut = without.find(path);
    if (cut == without.end() || cut->second == text) continue;
    if (const auto held = verdicts_.find(path); held != verdicts_.end() && held->second.text == text) {
      fails = fails || held->second.breaks;
      kept[path] = held->second;
    } else {
      taken.push_back({path, text});
    }
  }
  drift::core::parse::Parser parser{parse::DriftSpecLanguage::language()};
  for (const auto& file : parser.parseAll(taken, *executor_)) {
    const bool breaks = Api::breaksSyntax(file);
    fails = fails || breaks;
    kept[file.path] = WrittenVerdict{written.at(file.path), breaks};
  }
  verdicts_ = std::move(kept);
  return fails;
}

LeftOut History::append(Tick tick, const Files& files, const std::vector<std::string>& specs, std::unique_ptr<Workspace> read) {
  const std::string revision = tick.revision;
  const Workspace& workspace = *read;
  hints_->add(workspace.model());
  // the version's facts and its ladder side, built once and held: the timeline matches them with the version before,
  // held here since its own step, so it neither writes that version out nor builds its side again; the next step hands
  // them in as the version before (DS-1280). With the line, its own step and the next one read the same facts (DS-1246)
  auto now = std::make_unique<drift::core::facts::FactBase>();
  exporter::FactsExport(metamodel_).fill(workspace.model(), specs, *now);
  std::unique_ptr<drift::core::delta::LadderSide> side = ladder_.side(*now, drift::core::delta::Side::After);
  // the step's pairs, matched once by the timeline and read again by the line's overlay (DS-1279)
  std::optional<drift::core::delta::Correspondence> pairs;
  if (!timeline_.append(revision, beforeSide_.get(), *side, pairs)) {  // equal to the last: the one held stays
    spare_ = std::move(read);
    return LeftOut::Same;
  }
  ticks_.push_back(std::move(tick));
  last_ = files;
  if (line_) {
    auto print = std::make_unique<drift::core::delta::Print>(*now);
    if (before_) {  // what this step changed, read while the version before is at hand (DS-1153)
      const auto overlay =
          Workspace::overlayOf(pairs.value(), *beforeFacts_, *beforePrint_, *now, *print, ticks_[ticks_.size() - 2].revision, revision);
      const LineStep step(*before_, workspace, overlay, boxKinds());
      const Tick& last = ticks_.back();
      entries_.push_back({last, static_cast<std::int64_t>(lineSteps_.size()), step.counts(),
                          static_cast<std::int64_t>(before_->entityCount()), static_cast<std::int64_t>(workspace.entityCount()), ""});
      lineSteps_.push_back(step.json(last));
    }
    beforePrint_ = std::move(print);
    spare_ = std::move(before_);  // the version before last: the next version is read over it
    before_ = std::move(read);
  } else {
    spare_ = std::move(read);
  }
  beforeSide_ = std::move(side);  // the side first: it reads the facts it replaces until it goes
  beforeFacts_ = std::move(now);
  return LeftOut::No;
}

std::string History::lineIndex() const {
  drift::core::emit::JsonSink sink(false);
  sink.beginRecord();  // fields in byte order
  sink.field("entries").beginList();
  for (const LineEntry& e : entries_) {
    sink.beginRecord();
    sink.field("about").value(e.tick.about);
    sink.field("author").value(e.tick.author);
    sink.field("counts").beginRecord();
    for (const auto& [mark, count] : e.counts) sink.field(mark).integer(count);
    sink.endRecord();
    sink.field("date").value(e.tick.date);
    sink.field("entities").beginList().integer(e.entitiesBefore).integer(e.entitiesAfter).endList();
    sink.field("mr").integer(e.tick.mr);
    if (!e.tick.read.empty()) sink.field("read").value(e.tick.read);  // read without a retired construct (DS-1154)
    sink.field("revision").value(e.tick.revision);
    sink.field("step").integer(e.step);
    sink.field("title").value(e.tick.title);
    sink.field("why").value(e.why);
    sink.endRecord();
  }
  sink.endList();
  sink.field("lives");
  timeline_.lives(boxKinds()).write(sink);
  sink.endRecord();
  return sink.result();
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
    if (!tick.read.empty()) sink.field("read").value(tick.read);  // read without a retired construct (DS-1154)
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
