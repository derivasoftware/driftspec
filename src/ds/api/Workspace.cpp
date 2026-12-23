#include "drift/ds/api/Workspace.hpp"

#include "drift/core/delta/Ladder.hpp"
#include "drift/core/emit/NotImplemented.hpp"
#include "drift/core/emit/SinkFactory.hpp"
#include "drift/core/facts/FactBase.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/core/viewer/DeltaOverlay.hpp"
#include "drift/ds/api/Api.hpp"
#include "drift/ds/check/Report.hpp"
#include "drift/ds/export/FactsExport.hpp"
#include "drift/ds/export/JsonExport.hpp"
#include "drift/ds/export/MatchHints.hpp"
#include "drift/ds/export/StaleRevisions.hpp"
#include "drift/ds/format/DescriptionFactory.hpp"
#include "drift/ds/model/Identity.hpp"
#include "drift/ds/model/SequenceTree.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/query/Query.hpp"
#include "drift/ds/query/Walk.hpp"

namespace drift {
namespace ds {
namespace api {

Workspace Workspace::madeFor(const model::Metamodel& metamodel, const Files& files, Output output, const std::string& diagram,
                             std::size_t jobs, const std::string& folder, const std::string& question,
                             const std::vector<std::string>& specs, std::shared_ptr<model::Names> names) {
  Workspace made{service::UseCaseFactory(metamodel)};
  if (names) made.names_ = std::move(names);                                    // before the first model is bound (DS-1322)
  if (jobs > 1) made.executor_ = drift::core::exec::ExecutorFactory::of(jobs);  // -jN, asked for
  made.output_ = output;
  made.diagram_ = diagram;
  made.folder_ = folder;
  made.question_ = question;
  made.specs_ = specs;
  made.given_ = true;
  made.reload(files, false);  // a door asks no delta: the first reload asked one prints this model then
  return made;
}

Workspace::Workspace(const service::UseCaseFactory& useCases)
    : useCases_(useCases), metamodel_(useCases.metamodel()), output_(Output::Model), model_(useCases.metamodel()) {}

void Workspace::reload(const Files& files, bool delta) {
  // the model held before, printed now unless its print is kept: none before the first check (DS-1036)
  std::optional<drift::core::delta::Print> was;
  if (delta && print_)
    was = std::move(print_);
  else if (delta && given_ && loads_ > 0)
    was = printed();
  print_.reset(), delta_ = "null";
  parse(files);
  stale_ = true;
  if (!given_) return;  // loaded when a use case asks, for what it needs (DS-408)
  // made for an output: checked now, with the steps that output reads, as the Api loads it (DS-376, DS-420)
  Api api(metamodel_, names_);
  Bound bound = api.bound(this->files(), specs_, fragments_);
  selection_ = Api::stepsFor(output_, bound.model, diagram_, question_);
  keep(api.checked(std::move(bound), selection_));
  stale_ = false;
  ++loads_;
  if (!delta) return;
  drift::core::delta::Print now = printed();
  if (!was) {  // nothing checked before: everything is added
    drift::core::facts::FactBase none;
    none.seal();
    was.emplace(none);
  }
  const auto sink = drift::core::emit::SinkFactory::json(false);
  drift::core::delta::Print::diff(*was, now).emit(*sink);
  sink->described("model delta");
  delta_ = sink->result();
  print_ = std::move(now);
}

void Workspace::cite(CitedTests tests) {
  cited_ = std::move(tests);
  writeCited();
}

void Workspace::keep(model::Model model) {
  model_ = std::move(model);
  writeCited();
}

void Workspace::writeCited() {
  for (const auto& [verification, tests] : cited_.byVerification()) {
    const model::Entity* e = model_.find(verification);
    if (tests.empty() || e == nullptr || e->expected || e->kind != model::Kind::Verification) continue;
    const std::string shown = CitedTests::after(e->field("tests"), tests);
    model_.annotate(verification, "tests", shown);
  }
}

std::string Workspace::matchedFrom(const Workspace& before) const {
  drift::core::facts::FactBase was;
  drift::core::facts::FactBase now;
  exporter::FactsExport(before.metamodel_).fill(before.model_, before.specs_, was);
  exporter::FactsExport(metamodel_).fill(model_, specs_, now);
  exporter::MatchHints hints;
  hints.add(before.model_);
  hints.add(model_);
  const auto sink = drift::core::emit::SinkFactory::json(true);  // indented, as ds export prints the model
  drift::core::delta::Ladder(*executor_, hints).match(was, now).emit(*sink);
  sink->described("correspondence");
  return sink->result();
}

Comparison Workspace::compared(const Workspace& before) const {
  drift::core::facts::FactBase was;
  drift::core::facts::FactBase now;
  exporter::FactsExport(before.metamodel_).fill(before.model_, before.specs_, was);
  exporter::FactsExport(metamodel_).fill(model_, specs_, now);
  exporter::MatchHints hints;
  hints.add(before.model_);
  hints.add(model_);
  drift::core::delta::Correspondence pairs = drift::core::delta::Ladder(*executor_, hints).match(was, now);
  drift::core::delta::ModelDelta delta =
      drift::core::delta::Print::diff(drift::core::delta::Print(was), drift::core::delta::Print(now), pairs);
  return Comparison{std::move(was), std::move(now), std::move(pairs), std::move(delta)};
}

drift::core::viewer::DeltaOverlay Workspace::overlayFrom(const Workspace& before, const std::string& beforeName,
                                                         const std::string& afterName) const {
  drift::core::facts::FactBase was;
  drift::core::facts::FactBase now;
  exporter::FactsExport(before.metamodel_).fill(before.model_, before.specs_, was);
  exporter::FactsExport(metamodel_).fill(model_, specs_, now);
  exporter::MatchHints hints;
  hints.add(before.model_);
  hints.add(model_);
  const drift::core::delta::Correspondence pairs = drift::core::delta::Ladder(*executor_, hints).match(was, now);
  return overlayOf(pairs, was, drift::core::delta::Print(was), now, drift::core::delta::Print(now), beforeName, afterName);
}

drift::core::viewer::DeltaOverlay Workspace::overlayOf(const drift::core::delta::Correspondence& pairs,
                                                       const drift::core::facts::FactBase& was, const drift::core::delta::Print& wasPrint,
                                                       const drift::core::facts::FactBase& now, const drift::core::delta::Print& nowPrint,
                                                       const std::string& beforeName, const std::string& afterName) {
  const drift::core::delta::ModelDelta delta = drift::core::delta::Print::diff(wasPrint, nowPrint, pairs);
  drift::core::delta::Tick from;
  from.revision = beforeName;
  drift::core::delta::Tick to;
  to.revision = afterName;
  // "@name": the field ds's FactsExport writes an entity's name in, never one of a rename's changed fields
  return drift::core::viewer::DeltaOverlay::of(was, now, delta, &pairs, std::move(from), std::move(to), "@name");
}

std::string Workspace::changesFrom(const Workspace& before, const std::string& beforeName, const std::string& afterName) const {
  const Comparison c = compared(before);
  drift::core::delta::Tick from;
  from.revision = beforeName;
  drift::core::delta::Tick to;
  to.revision = afterName;
  const auto overlay = drift::core::viewer::DeltaOverlay::of(c.was, c.now, c.delta, &c.pairs, std::move(from), std::move(to), "@name");
  const auto sink = drift::core::emit::SinkFactory::json(true);  // indented, as ds delta match prints the pairs
  sink->beginRecord();
  sink->field("changes");
  overlay.emit(*sink);
  sink->field("findings");
  exporter::JsonExport(metamodel_).findings(exporter::StaleRevisions::of(metamodel_, before.model_, model_, c.delta, c.pairs), *sink);
  sink->endRecord();
  sink->described("model changes");
  return sink->result();
}

drift::core::delta::Print Workspace::printed() const {
  drift::core::facts::FactBase facts;
  exporter::FactsExport(metamodel_).fill(model_, specs_, facts);
  return drift::core::delta::Print(facts);
}

void Workspace::parse(const Files& files) {
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  std::map<std::string, drift::core::parse::ParsedFile> kept;
  std::vector<std::pair<std::string, std::string>> changed;  // what is read again: in one call, through driftcore
  for (const auto& [path, text] : files) {
    const auto held = parsed_.find(path);
    if (held != parsed_.end() && held->second.text == text)
      kept[path] = held->second;
    else
      changed.push_back({path, text});
  }
  for (auto& file : parser.parseAll(changed, *executor_)) kept[file.path] = std::move(file);  // one thread unless -jN
  parsed_ = std::move(kept);
}

std::vector<drift::core::parse::ParsedFile> Workspace::files() const {
  std::vector<drift::core::parse::ParsedFile> out;
  for (const auto& p : parsed_) out.push_back(p.second);
  return out;
}

service::Outcome Workspace::run(const std::string& name, const service::Request& request, drift::core::emit::ISink& sink) {
  prepare(name, request);
  return useCases_.of(name)->run(model_, request, sink);
}

void Workspace::prepare(const std::string& name, const service::Request& request) {
  const std::unique_ptr<service::IUseCase> use = useCases_.of(name);
  const Api api(metamodel_, names_);
  if (stale_) {  // bound once: what the use case reads of the bound model says what is checked
    Bound bound = api.bound(files(), specs_, fragments_);
    selection_ = selection_.joined(use->needs(bound.model, request));
    keep(api.checked(std::move(bound), selection_));
    stale_ = false;
    ++loads_;
    return;
  }
  const check::Selection needs = use->needs(model_, request);
  if (selection_.covers(needs)) return;
  // a checked model takes no more steps: bound again, with every step asked so far
  selection_ = selection_.joined(needs);
  keep(api.checked(api.bound(files(), specs_, fragments_), selection_));
  ++loads_;
}

// Every answer is written by a JSON sink asked for here, at the engine's edge, and taken whole (DS-397).
std::string Workspace::texts(const std::vector<std::string>& list) {
  const auto sink = drift::core::emit::SinkFactory::json(false);
  sink->beginList();
  for (const auto& t : list) sink->value(t);
  sink->endList();
  return sink->result();
}

std::string Workspace::text(const std::string& value) {
  const auto sink = drift::core::emit::SinkFactory::json(false);
  sink->value(value);
  return sink->result();
}

std::string Workspace::exportModel() const {
  const auto sink = drift::core::emit::SinkFactory::json(false);
  exporter::JsonExport(metamodel_).render(model_, *sink);
  return sink->result();
}

std::string Workspace::report() const { return Api(metamodel_, names_).report(model_); }

std::string Workspace::places(const std::string& id) const {
  const auto sink = drift::core::emit::SinkFactory::json(false);
  const model::Entity* e = model_.find(id);
  exporter::JsonExport(metamodel_).places(e ? e->written : std::vector<model::FieldPlace>{}, *sink);
  return sink->result();
}

std::string Workspace::find(const std::string& id) const {
  const auto sink = drift::core::emit::SinkFactory::json(false);
  const model::Entity* e = model_.find(id);
  if (e)
    exporter::JsonExport(metamodel_).entity(*e, model_, *sink);
  else
    sink->null();
  return sink->result();
}

std::string Workspace::relations(const std::vector<model::Relation>& relations) const {
  const auto sink = drift::core::emit::SinkFactory::json(false);
  exporter::JsonExport(metamodel_).relations(relations, *sink);
  return sink->result();
}

std::string Workspace::from(const std::string& id) const { return relations(model_.index().from(id)); }

std::string Workspace::to(const std::string& id) const { return relations(model_.index().to(id)); }

std::string Workspace::touching(const std::string& id) const { return relations(model_.index().touching(id)); }

std::string Workspace::members(const std::string& scope) const { return texts(model_.index().members(scope)); }

std::string Workspace::parent(const std::string& id) const { return text(model_.index().parent(id)); }

std::string Workspace::children(const std::string& id) const { return texts(model_.index().children(id)); }

std::string Workspace::revisionOf(const std::string& artefact) const { return text(model_.index().revisionOf(artefact)); }

std::string Workspace::tree(const std::string& sequence) const {
  const model::SequenceTree tree(model_, sequence);
  const auto sink = drift::core::emit::SinkFactory::json(false);
  sink->beginRecord().field("frames").beginList();
  for (const auto& f : tree.frames()) {
    sink->beginRecord()
        .field("at")
        .integer(tree.at(f))
        .field("else")
        .value(tree.hasElse(f) ? tree.firstOf(f, static_cast<int>(tree.sides(f).size()) - 1) : "")
        .field("else_scenario")
        .value(tree.hasElse(f) ? tree.scenario(f, static_cast<int>(tree.sides(f).size()) - 1) : "");
    sink->field("first").value(tree.first(f)).field("frame").value(tree.frameOf(f)).field("id").value(f);
    sink->field("kind").value(model_.find(f)->field("kind")).field("scenario").value(tree.scenario(f, 0));
    sink->field("two_sides")
        .boolean(tree.sides(f).size() > 2 || (tree.hasElse(f) && (!tree.firstOf(f, 1).empty() || !tree.scenario(f, 1).empty())))
        .endRecord();
  }
  sink->endList().field("messages").beginList();
  for (const auto& m : tree.messages()) sink->beginRecord().field("frame").value(tree.frameOf(m)).field("id").value(m).endRecord();
  sink->endList().field("sequence").value(sequence).endRecord();
  return sink->result();
}

std::string Workspace::steps(const std::string& sequence, const std::string& path) const {
  const auto sink = drift::core::emit::SinkFactory::json(false);
  sink->beginList();
  for (const auto& t : query::Walker(model_).steps(sequence, path))
    sink->beginRecord().field("message").value(t.message).field("next").value(t.next).field("next_path").value(t.nextPath).endRecord();
  sink->endList();
  return sink->result();
}

std::string Workspace::walk(const std::string& sequence, const std::string& path, int depth) const {
  const auto sink = drift::core::emit::SinkFactory::json(false);
  sink->beginList();
  for (const auto& w : query::Walker(model_).walk(sequence, path, depth))
    sink->beginRecord().field("depth").integer(w.depth).field("message").value(w.message).endRecord();
  sink->endList();
  return sink->result();
}

std::string Workspace::answers(const std::vector<query::Answer>& answers) {
  const auto sink = drift::core::emit::SinkFactory::json(false);
  format::DescriptionFactory::answers(answers)->describe(*sink);
  return sink->result();
}

// the questions asked through the query's interface, as the browser asks them (DS-405); shows is one of them
std::string Workspace::ask(const std::string& question, const std::string& subject) const {
  return answers(query::QueryFactory::of(model_, metamodel_)->ask(question, subject));
}

std::string Workspace::shows(const std::string& diagram) const { return ask("shows", diagram); }

// render and page are the surface of a workspace made with madeFor (DS-474): see-design run over the model it holds,
// with no prepare, since madeFor checked it for what it gives. A long-lived workspace made over its use cases holds a
// stale model until a use case runs, so it asks run, never these.
std::string Workspace::drawnBoxes(const std::vector<std::string>& boxes, int width) const {
  if (boxes.empty()) return "";
  model::Model drawing = model_;  // a copy: the diagram is the drawing's, never the design's (DS-1116 keeps it sound)
  model::Entity diagram;
  diagram.kind = model::Kind::Diagram;
  diagram.name = "DS_Delta_Boxes";
  diagram.id = model::Identity::ofDiagram(diagram.name).text();
  diagram.fields["kind"] = "class";
  std::string include;
  for (const std::string& box : boxes) include += (include.empty() ? "" : ", ") + box;
  diagram.fields["include"] = include;
  drawing.declare(std::move(diagram));
  service::Request asked{{{"format", "svg"}, {"diagram", "DS_Delta_Boxes"}, {"width", std::to_string(width)}}};
  if (!folder_.empty()) asked.arguments["workspace"] = folder_;
  const auto sink = drift::core::emit::SinkFactory::of("text", false);
  if (useCases_.of("see-design")->run(drawing, asked, *sink).name != "default") return "";
  return sink->result();
}

std::string Workspace::render(const std::string& diagram, const std::string& format, int width) const {
  // a diagram is its IR: the IR, its layout and its cells are described in compact JSON, the layout and the cells a
  // line after (DS-398); a drawing in svg or text is see-design's, written as it is into the text sink (DS-474); a
  // name that is none of them is a pair ds does not write, said before anything is drawn (DS-453)
  const bool described = format == "ir" || format == "layout" || format == "cells";
  if (!described && format != "svg" && format != "text")
    throw drift::core::emit::NotImplemented("diagram", format, {"cells", "ir", "layout", "svg", "text"});
  const auto sink = drift::core::emit::SinkFactory::of(described ? "json" : "text", false);
  const service::Outcome outcome = seen({{{"format", format}, {"diagram", diagram}, {"width", std::to_string(width)}}}, *sink);
  if (outcome.name != "default") return "";  // no such diagram
  return sink->result() + (format == "layout" || format == "cells" ? "\n" : "");
}

// see-design run over the model this workspace holds, for render and page. Neither handler fires in practice: render
// checks the format before it runs, both build the request themselves, and see-design is always one of the use cases.
// A BadRequest becomes NotImplemented only because these doors build their own request: one here would be a bug in
// Workspace, said as the one failure render promises.
service::Outcome Workspace::seen(const service::Request& request, drift::core::emit::ISink& sink) const {
  service::Request asked = request;  // every drawing names its files from the folder they were read from (REQ-00763-1)
  if (!folder_.empty() && !asked.arguments.count("workspace")) asked.arguments["workspace"] = folder_;
  try {
    return useCases_.of("see-design")->run(model_, asked, sink);
  } catch (const service::BadRequest& e) {
    throw drift::core::emit::NotImplemented("diagram", request.getOr("format", ""), {});
  }
}

std::string Workspace::boxOf(const std::string& key, const std::set<std::string>& boxKinds) const {
  std::string at = key;
  for (int depth = 0; depth < 32 && !at.empty(); ++depth) {  // a box is never deeper than that; a cycle ends there
    const model::Entity* e = model_.find(at);
    if (!e) return "";
    if (boxKinds.count(metamodel_.nameOf(e->kind))) return at;
    at = e->scope;
  }
  return "";
}

std::string Workspace::fieldOf(const std::string& key, const std::string& field, bool& out_found) const {
  const model::Entity* e = model_.find(key);
  out_found = e != nullptr;
  if (!e) return "";
  if (field == "parent") return e->scope;
  if (field == "kind") return metamodel_.nameOf(e->kind);
  if (field == "@name" || field == "name") return e->name;
  if (field == "@flags") {
    std::string flags;
    for (const auto& flag : e->flags) flags += (flags.empty() ? "" : ",") + flag;
    return flags;
  }
  const auto found = e->fields.find(field);
  out_found = found != e->fields.end();
  return out_found ? found->second : "";
}

std::string Workspace::nameOf(const std::string& key) const {
  const model::Entity* e = model_.find(key);
  return e ? e->name : "";
}

std::size_t Workspace::entityCount() const { return model_.entities().size(); }

bool Workspace::listsField(const std::string& key, const std::string& field) const {
  const model::Entity* e = model_.find(key);
  if (!e) return false;
  const model::FieldSpec* spec = metamodel_.fieldOf(e->kind, field);
  return spec != nullptr && (spec->type == model::FieldType::Names || spec->type == model::FieldType::Patterns);
}

std::string Workspace::page(const std::string& title, const std::vector<std::string>& focus, bool line) const {
  // the viewer's page is see-design's (DS-474), written as it is into the text sink: the identities it opens framed
  // on travel one a line
  std::string framed;
  for (const auto& id : focus) framed += id + "\n";
  const auto sink = drift::core::emit::SinkFactory::text();
  // with line, the page carries the live session's Delta tab, which reads the line from the session (DS-1153)
  std::map<std::string, std::string> asked{{"format", "html"}, {"title", title}, {"focus", framed}};
  if (line) asked["line"] = "true";
  seen({asked}, *sink);
  return sink->result();
}

std::string Identity::qualify(const std::string& scope, const std::string& name) { return model::Scope(scope).qualify(name).text(); }
std::string Identity::outer(const std::string& scope) { return model::Scope(scope).outer().text(); }
std::string Identity::boxOf(const std::string& scope) { return model::Scope(scope).box().text(); }
std::string Identity::packageOf(const std::string& scope) { return model::Scope(scope).package().text(); }
std::string Identity::behaviourOf(const std::string& id) { return model::Identity(id).behaviour().text(); }
std::string Identity::subjectOf(const std::string& id) { return model::Identity(id).subject().text(); }
std::string Identity::scenarioOf(const std::string& id) { return model::Identity(id).scenario(); }
std::string Identity::withoutRevision(const std::string& id) { return model::ArtefactName(id).withoutRevision().text(); }

}  // namespace api
}  // namespace ds
}  // namespace drift
