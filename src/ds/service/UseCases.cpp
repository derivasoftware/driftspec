#include "drift/ds/service/UseCases.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <set>

#include "drift/core/emit/NotImplemented.hpp"
#include "drift/core/emit/SinkFactory.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/core/render/Text.hpp"
#include "drift/core/text/Text.hpp"
#include "drift/core/theme/Theme.hpp"
#include "drift/core/viewer/ViewerPalette.hpp"
#include "drift/ds/export/JsonExport.hpp"
#include "drift/ds/format/DescriptionFactory.hpp"
#include "drift/ds/format/FormatFactory.hpp"
#include "drift/ds/format/RequirementOrder.hpp"
#include "drift/ds/format/RequirementRows.hpp"
#include "drift/ds/model/Identity.hpp"
#include "drift/ds/model/Manual.hpp"
#include "drift/ds/model/Spelling.hpp"
#include "drift/ds/model/Walkthroughs.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/Drawings.hpp"

namespace drift {
namespace ds {
namespace service {

// ---- UC-00001-1 ------------------------------------------------------------------------------------------------

check::Report CheckDesign::report(const model::Model& model) const { return check::Report::of(model, metamodel_); }

check::Selection CheckDesign::needs(const model::Model&, const Request& request) const {
  // every step; with every-breach, each breach of a rule its own finding (DS-1140)
  const check::Selection every = check::Selection::every();
  return request.flag("every-breach") ? every.withEveryBreach() : every;
}

Outcome CheckDesign::run(const model::Model& model, const Request& request, drift::core::emit::ISink& sink) const {
  const check::Report document = report(model);
  // the workspace as its door was given it is where the report says the open coverage is listed (DS-431)
  format::DescriptionFactory::report(document, request.getOr("workspace", ""))->describe(sink);
  if (!document.errors) return {"default"};
  return {"errors", std::to_string(document.errors) + (document.errors == 1 ? " error is" : " errors are") + " among the findings"};
}

// ---- UC-00002-2 ------------------------------------------------------------------------------------------------

drift::core::scene::SceneDocument SeeDesign::viewer(const model::Model& model) const { return scene::Scene(model, metamodel_).build(); }

std::optional<drift::core::render::IrDocument> SeeDesign::diagram(const model::Model& model, const std::string& name) const {
  return render::IrExport(model, metamodel_).document(model::Identity::ofDiagram(name).text());
}

// a diagram is not drawn of what did not read whole (DS-433): a file of its own, or one that declares what it shows,
// that did not parse may hold the very boxes it draws. A diagram that is missing or shows nothing may have been lost to
// any of them; a file it does not read stops nothing (DS-411)
std::string SeeDesign::unread(const model::Model& model, const std::string& name, const std::string& workspace) const {
  std::set<std::string> reads;
  const model::Entity* d = model.find(model::Identity::ofDiagram(name).text());
  if (d) reads.insert(d->location.file);
  std::size_t shown = 0;
  for (const auto& a : query::QueryFactory::of(model, metamodel_)->ask("shows", name))
    if (const model::Entity* e = a.kind == "error" ? nullptr : model.find(a.id)) {
      reads.insert(e->location.file);
      ++shown;
    }
  const bool lost = !d || shown == 0;  // missing, or showing nothing: what did not parse may be why
  std::string said;
  std::size_t count = 0;
  for (const auto& f : model.findings()) {
    if ((f.code != "E-SYNTAX" && f.code != "E-ENCODING") || !(lost || reads.count(f.location.file))) continue;
    said += f.location.file + ":" + std::to_string(f.location.line) + ":" + std::to_string(f.location.column) + "  " + f.code + "  " +
            f.message + "\n";
    ++count;
  }
  if (!count) return "";
  const std::string files = count == 1 ? "a file" : std::to_string(count) + " files";
  const std::string verb = count == 1 ? "does" : "do";
  if (!lost) return said + name + " is not drawn: " + files + " it reads " + verb + " not read whole";
  return said + name + (d ? " shows nothing" : " is not found") + ", and " + files + " of " + workspace + " " + verb +
         " not read whole: what did not parse may be why";
}

check::Selection SeeDesign::needs(const model::Model& bound, const Request& request) const {
  const std::string format = request.getOr("format", "json");
  if (format == "json" || format == "html" || format == "report" || format == "csv" || format == "md")
    return check::Selection::every();  // the viewer, the report and its tables show all a check derives
  // a drawing shows relations, calls and couplings, and stereotypes; a table is the answers of its rules (DS-268, DS-376)
  const check::Selection drawing = check::Selection::of({check::Step::Linker, check::Step::Behaviour, check::Step::Derivation});
  const std::string id = model::Identity::ofDiagram(request.getOr("diagram", "")).text();
  if (bound.formulas().count(id)) return drawing.with(check::Step::Rules);
  // a class diagram that shows rules says what they speak of and where they break: it asks for them (DS-1023)
  const model::Entity* diagram = bound.find(id);
  if (diagram) {
    const std::vector<std::string> shown = drift::core::text::splitTrimmed(diagram->field("show"), ',');
    if (std::find(shown.begin(), shown.end(), "rules") != shown.end()) return drawing.with(check::Step::Rules);
  }
  return drawing;
}

std::vector<std::string> SeeDesign::formats() { return {"cells", "csv", "html", "ir", "json", "layout", "md", "report", "svg", "text"}; }

Outcome SeeDesign::run(const model::Model& model, const Request& request, drift::core::emit::ISink& sink) const {
  const std::string format = request.getOr("format", "json");
  const std::vector<std::string> there = formats();
  if (std::find(there.begin(), there.end(), format) == there.end()) throw drift::core::emit::NotImplemented("diagram", format, there);
  if (format == "json") {
    const drift::core::scene::SceneDocument document = viewer(model);
    format::DescriptionFactory::scene(document)->describe(sink);
    return {"default", warnings(document)};
  }
  if (format == "html") return page(model, request, sink);
  if (format == "report") return report(model, request, sink);
  if (format == "csv" || format == "md") return table(model, format, request, sink);
  return drawn(model, format, request, sink);
}

Outcome SeeDesign::report(const model::Model& model, const Request& request, drift::core::emit::ISink& sink) const {
  const std::string workspace = request.getOr("workspace", "");
  std::string title = request.getOr("title", "");
  if (title.empty() && !workspace.empty()) {
    const std::filesystem::path folder = std::filesystem::path(workspace).lexically_normal();
    title = (folder.has_filename() ? folder.filename() : folder.parent_path().filename()).string();
  }
  drift::core::format::FormatOptions options;
  options.title = title;
  // the viewer's look, its values filled in, then the reader's: the viewer's colours are driftcore's (DS-1186)
  static const drift::core::theme::Theme viewerTheme{drift::core::viewer::ViewerPalette::palette()};
  options.css = viewerTheme.filled(viewerTheme.pageStyleSheet("viewer"), viewerTheme.page("viewer")) + request.getOr("css", "");
  options.drawings = render::Drawings::of(model, metamodel_, look_, workspace);  // every diagram, as render draws it
  const auto inside = drift::core::emit::SinkFactory::json(false);
  sink.verbatim(format::FormatFactory::scene().at("report")->write(viewer(model), options, *inside));
  return {"default"};
}

// the requirements of a selection as a table (DS-195): those the diagram asked shows, by the report's rule, or every
// one; the writer is handed them as the identities its options focus on
Outcome SeeDesign::table(const model::Model& model, const std::string& format, const Request& request,
                         drift::core::emit::ISink& sink) const {
  const drift::core::scene::SceneDocument document = viewer(model);
  const std::string diagram = request.getOr("diagram", "");
  const auto selected = format::RequirementRows::selected(document, diagram);
  if (!selected) return {"no-diagram", "no diagram named " + diagram};
  drift::core::format::FormatOptions options;
  options.focus = *selected;
  const auto inside = drift::core::emit::SinkFactory::json(false);
  sink.verbatim(format::FormatFactory::scene().at(format)->write(document, options, *inside));
  return {"default"};
}

Outcome SeeDesign::page(const model::Model& model, const Request& request, drift::core::emit::ISink& sink) const {
  // framed on what the diagram asked shows (DS-126), or on the identities the request names
  std::vector<std::string> focus = request.lines("focus");
  const std::string diagram = request.getOr("diagram", "");
  if (!diagram.empty()) {
    const auto shown = query::QueryFactory::of(model, metamodel_)->ask("shows", diagram);
    if (!shown.empty() && shown.front().kind == "error") return {"no-diagram", "no diagram named " + diagram};
    focus.clear();
    for (const auto& a : shown) focus.push_back(a.id);
  }
  drift::core::format::FormatOptions options;
  options.title = request.getOr("title", "");
  options.css = request.getOr("css", "");
  options.focus = focus;
  options.embed = request.flag("embed");
  options.height = request.number("height", "640");
  options.lives = request.getOr("lives", "");  // a history's box lives: the page carries the global map and the replay (DS-1082)
  options.line = request.flag("line");         // the live session's Delta tab, its line read from the session (DS-1153)
  // a page whose scene has a walkthrough carries every diagram drawn as render draws it in svg, the cards its steps
  // show (DS-470); any other page is written as it was
  const drift::core::scene::SceneDocument document = viewer(model);
  if (!document.walkthroughs.empty()) options.drawings = render::Drawings::of(model, metamodel_, look_, request.getOr("workspace", ""));
  // the page is the scene in JSON inside its template: the scene and the focus travel compact inside it, written into
  // a sink of their own; the page, written whole, is handed to the sink lent
  const auto inside = drift::core::emit::SinkFactory::json(false);
  sink.verbatim(format::FormatFactory::scene().at("html")->write(document, options, *inside));
  return {"default", warnings(document)};
}

std::string SeeDesign::warnings(const drift::core::scene::SceneDocument& document) {
  if (document.styles.empty()) return "";
  std::string out;
  for (const auto& w : format::DescriptionFactory::warnings(document))
    out += (out.empty() ? "" : "\n") + std::string("warning: ") + (w.file.empty() ? "" : w.file + ":" + std::to_string(w.line) + ": ") +
           w.message;
  return out;
}

Outcome SeeDesign::drawn(const model::Model& model, const std::string& format, const Request& request,
                         drift::core::emit::ISink& sink) const {
  const std::string& name = request.get("diagram");
  if (request.flag("whole")) {  // asked whole, as the command line asks: what did not read whole is said, not drawn (DS-433)
    const std::string why = unread(model, name, request.getOr("workspace", ""));
    if (!why.empty()) return {"no-diagram", why};
  }
  // a walkthrough is no single picture (DS-857): as text it is its steps, numbered; any other drawing is asked of its page.
  // A diagram is bound at the identity of its name, so only one found there as a walkthrough reads the walkthroughs: any
  // other drawing costs no pass over the model (DS-931)
  const model::Entity* named = model.find(model::Identity::ofDiagram(name).text());
  const bool walked = named && named->kind == model::Kind::Diagram && named->field("kind") == "walkthrough";
  for (const model::Walkthrough& walk : walked ? model::Walkthroughs::of(model) : std::vector<model::Walkthrough>{}) {
    if (walk.name != name) continue;
    if (format != "text") {
      const std::string workspace = request.getOr("workspace", "<workspace>");
      throw BadRequest("a walkthrough is no single drawing: ds render " + workspace + " -f html shows it in its page, ds render " +
                       workspace + " " + name + " -f text lists its steps");
    }
    sink.verbatim(steps(walk));
    return {"default"};
  }
  std::optional<drift::core::render::IrDocument> document = diagram(model, name);
  if (!document) return {"no-diagram", "no diagram named " + name};
  render::Drawings::fromWorkspace(request.getOr("workspace", ""), *document);
  const std::string said = warning(*document);
  if (format == "svg" || format == "text") {
    // a drawing, drawn here and handed to the sink as it is: a bridge until a figure is described as marks (DS-463)
    sink.verbatim(picture(*document, format, request));
    return {"default", said};
  }
  // each is handed the document (DS-458): the sink lent receives the drawing alone, never read back
  if (format == "ir") {
    format::DescriptionFactory::ir(*document)->describe(sink);
    return {"default", said};
  }
  const int width = request.number("width", "0");
  const auto description = format == "layout" ? format::DescriptionFactory::layout(*document, look_, width)
                                              : format::DescriptionFactory::cells(*document, look_, width);
  description->describe(sink);
  return {"default", said};
}

std::string SeeDesign::steps(const model::Walkthrough& walk) {
  std::string out = (walk.title.empty() ? walk.name : walk.title) + "\n";
  for (const model::WalkStep& step : walk.steps) {
    out += "\n" + std::to_string(step.n) + ". " + step.title + "\n";
    out += "   shows " + step.show + (step.scenario.empty() ? "" : " / " + step.scenario) + "\n";
    for (const std::string& line : drift::core::text::wrap(step.text, 76)) out += "   " + line + "\n";
  }
  return out;
}

std::string SeeDesign::warning(const drift::core::render::IrDocument& document) const {
  std::string said;
  const std::string& name = document.title;
  const model::FieldSpec* spec = metamodel_.fieldOf(model::Kind::Diagram, "kind");
  if (spec && std::find(spec->values.begin(), spec->values.end(), document.kind) == spec->values.end())
    said = name + ": " + document.kind + " is not a kind of diagram; drawn as a class diagram";
  const bool table = document.drawnAsTable() && !document.table->rows.empty();  // one column is drawn too (DS-778)
  if (!table && document.nodes.empty() && document.edges.empty() && !document.notice.empty())
    said += (said.empty() ? "" : "\n") + name + " is empty: " + document.notice;
  return said;
}

std::string SeeDesign::picture(const drift::core::render::IrDocument& document, const std::string& format, const Request& request) const {
  const int width = request.number("width", "0");
  if (format == "svg") return render::Drawings::svg(document, look_, width);  // as a walkthrough's cards are drawn (DS-470)
  return drift::core::render::Text(look_.theme(), look_.notation()).render(document, request.flag("color"), width);
}

// ---- UC-00004-1 ------------------------------------------------------------------------------------------------

std::vector<query::Answer> AskModel::ask(const model::Model& model, const std::string& question, const std::string& subject) const {
  return query::Query(model, metamodel_).ask(question, subject);
}

check::Selection AskModel::stepsOf(const model::Model& bound, const std::string& question, const std::string& subject) {
  // a question that reads no findings asks only the steps a drawing asks for (DS-932): what is declared, its
  // relations and calls, and what the diagrams show; the findings, the coverage and what the check writes of a
  // design (escapes, what is linked to an artefact, a behaviour's own) need every step
  static const std::set<std::string> drawn{"coupling", "diagrams", "entities", "names", "relations", "shows", "specs", "walkthroughs"};
  if (!drawn.count(question)) return check::Selection::every();
  const check::Selection drawing = check::Selection::of({check::Step::Linker, check::Step::Behaviour, check::Step::Derivation});
  const std::string id = model::Identity::ofDiagram(subject).text();
  return question == "shows" && bound.formulas().count(id) ? drawing.with(check::Step::Rules) : drawing;  // a table: its rules' answers
}

check::Selection AskModel::needs(const model::Model& bound, const Request& request) const {
  return stepsOf(bound, request.getOr("question", ""), request.getOr("subject", ""));
}

Outcome AskModel::run(const model::Model& model, const Request& request, drift::core::emit::ISink& sink) const {
  const std::vector<query::Answer> answers = ask(model, request.get("question"), request.getOr("subject", ""));
  format::DescriptionFactory::answers(answers)->describe(sink);  // an error is an answer too: said as the others are
  // nothing found is said in a line, beside an answer that stays empty, so the exit stays 0 (DS-907)
  if (answers.empty()) return {"default", "ds query: " + query::Query::whyEmpty(request.get("question"), request.getOr("subject", ""))};
  if (answers.front().kind != "error") return {"default"};
  // what was wrong with the question, and when it is no question at all the ones there are
  const query::Answer& error = answers.front();
  const bool unknown = error.detail.find("not a question") != std::string::npos;
  return {"unknown-question", error.id + ": " + error.detail + (unknown ? "\nquestions: " + query::Query::usage() : "")};
}

// ---- UC-00005-1 ------------------------------------------------------------------------------------------------

check::Selection HandModel::needs(const model::Model&, const Request&) const { return check::Selection::every(); }

Outcome HandModel::run(const model::Model& model, const Request&, drift::core::emit::ISink& sink) const {
  exporter::JsonExport(metamodel_).render(model, sink);
  return {"default"};
}

// ---- UC-00006-1 ------------------------------------------------------------------------------------------------

std::string LearnLanguage::page(const std::string& topic) const { return model::Manual(metamodel_).page(topic); }

check::Selection LearnLanguage::needs(const model::Model&, const Request&) const { return check::Selection::of({}); }

// The page as ds manual has written it: as structure its fields in byte order, as ds manual --json writes them (DS-397);
// as presentation its text, as ds manual prints it (DS-409). An unknown topic lists the ones there are.
Outcome LearnLanguage::run(const model::Model&, const Request& request, drift::core::emit::ISink& sink) const {
  const std::string topic = request.getOr("topic", "");
  const model::Manual book(metamodel_);
  const std::string text = book.page(topic);
  if (text.empty()) {
    // a topic written in other capitals or one letter off is named, and the topics come a line at a time (DS-855)
    const auto lower = [](std::string s) {
      for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
      return s;
    };
    std::string topics, line, near;
    for (const auto& t : book.topics()) {
      if (lower(t) == lower(topic)) return {"no-topic", "no page '" + topic + "' in the manual: did you mean " + t + "?"};
      if (near.empty() && t.size() >= 3 && model::Spelling::oneEditApart(lower(topic), lower(t))) near = t;
      if (!line.empty() && line.size() + t.size() > 100) {
        topics += "\n" + line;
        line.clear();
      }
      line += (line.empty() ? "  " : " ") + t;
    }
    if (!near.empty()) return {"no-topic", "no page '" + topic + "' in the manual: did you mean " + near + "?"};
    return {"no-topic", "no page '" + topic + "' in the manual; there are:" + topics + "\n" + line};
  }
  sink.beginRecord();
  if (const drift::core::finding::CodeRow<drift::ds::model::Code>* c = metamodel_.codeOf(topic)) {
    sink.field("code").beginRecord().field("code").value(c->code).field("fix").value(c->fix).field("meaning").value(c->meaning);
    sink.field("severity").value(metamodel_.severityOf(c->severity).name).endRecord();
  }
  const model::KindSpec* kind = nullptr;  // the kind the topic names, the last when two did
  for (const auto& k : metamodel_.kinds())
    if (topic == metamodel_.nameOf(k.kind)) kind = &k;
  if (kind) {
    sink.field("kind")
        .beginRecord()
        .field("category")
        .value(model::Metamodel::categoryName(kind->category))
        .field("example")
        .value(kind->example)
        .field("fields")
        .beginList();
    for (const auto& f : kind->fields) {
      sink.beginRecord().field("meaning").value(f.meaning).field("name").value(f.name).field("source").value(
          metamodel_.fieldSourceName(f.source));
      sink.field("type").value(metamodel_.fieldTypeName(f.type)).field("values").beginList();
      for (const auto& v : f.values) sink.value(v);
      sink.endList().endRecord();
    }
    sink.endList().field("flags").beginList();
    for (const auto& flag : kind->flags) sink.value(flag);
    sink.endList().field("meaning").value(kind->meaning).field("syntax").value(kind->syntax).endRecord();
  }
  sink.field("text").value(text).field("topic").value(topic.empty() ? "index" : topic);
  if (topic.empty()) {
    sink.field("topics").beginList();
    for (const auto& t : book.topics()) sink.value(t);
    sink.endList();
  }
  sink.endRecord();
  // a paragraph is its text and a line break, and every page ends its last line: the page as it is printed
  const std::string_view page(text);
  sink.paragraph(page.back() == '\n' ? page.substr(0, page.size() - 1) : page);
  return {"default"};
}

// ---- UC-00007-1 ------------------------------------------------------------------------------------------------

std::vector<std::string> EditDesign::expectedAt(const std::string& text, int line, int column) const {
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  return parser.expectedAt(text, line, column);
}

check::Selection EditDesign::needs(const model::Model&, const Request&) const { return check::Selection::of({}); }

Outcome EditDesign::run(const model::Model&, const Request& request, drift::core::emit::ISink& sink) const {
  const std::vector<std::string> words = expectedAt(request.get("text"), request.number("line", ""), request.number("column", ""));
  sink.beginList();
  for (const auto& word : words) sink.value(word);
  sink.endList();
  return {"default"};
}

// ---- the factory -----------------------------------------------------------------------------------------------

// ---- UC-00008-1 ------------------------------------------------------------------------------------------------

// the manual's page asks for no design; the design is read whole, as the playground has always been given it
check::Selection PlayDesign::needs(const model::Model&, const Request& request) const {
  return request.getOr("part", "design") == "manual" ? check::Selection::of({}) : check::Selection::every();
}

void PlayDesign::manual(const std::string& topic, drift::core::emit::ISink& sink) const {
  const model::Manual book(metamodel_);  // made from the metamodel the playground's engine holds (DS-342)
  sink.beginRecord().field("manual").beginRecord();
  if (topic.empty()) {
    sink.field("guides").beginList();
    for (const auto& guide : book.guides()) sink.value(guide.first);
    sink.endList();
  }
  sink.field("text").value(book.page(topic)).field("topic").value(topic);
  if (topic.empty()) {
    sink.field("topics").beginList();
    for (const auto& t : book.topics()) sink.value(t);
    sink.endList().field("version").value(metamodel_.version());  // the driftspec this engine is (DS-825)
  }
  sink.endRecord().endRecord();
}

void PlayDesign::artefacts(const model::Model& model, drift::core::emit::ISink& sink) const {
  std::vector<const model::Entity*> listed;  // what the table lists, and what each sits under: the report's order (DS-270)
  std::vector<format::RequirementEntry> entries;
  for (const auto& p : model.entities()) {
    const model::Entity& e = p.second;
    if (e.expected) continue;
    if (e.kind != model::Kind::Requirement && e.kind != model::Kind::Constraint && e.kind != model::Kind::UseCase) continue;
    std::string parent;  // a use case sits under what it satisfies, as the page has always shown it
    for (const auto& r : model.index().relationsFrom(e.id))
      if (r.kind == "refines" || (e.kind == model::Kind::UseCase && r.kind == "satisfies")) parent = r.to;
    listed.push_back(&e);
    entries.push_back({e.id, metamodel_.nameOf(e.kind), parent});
  }
  sink.beginList();
  for (const format::RequirementPlace& place : format::RequirementOrder::of(entries)) {
    const model::Entity& e = *listed[place.at];
    std::string level;
    if (e.kind == model::Kind::Requirement)
      level =
          e.scope.empty() || model::Scope(e.scope).isSystem() ? "system" : model::Identity(model::Scope(e.scope).box().text()).lastName();
    const std::vector<model::Relation> reaching = model.index().to(e.id);
    sink.beginRecord().field("depth").integer(place.depth).field("id").value(e.id).field("keptBy").beginList();
    for (const auto& r : reaching)
      if (r.kind == "satisfies" || r.kind == "constrained-by" || r.kind == "realises") sink.value(r.from);
    sink.endList().field("kind").value(entries[place.at].kind).field("level").value(level).field("parent").value(entries[place.at].parent);
    sink.field("provedBy").beginList();
    for (const auto& r : reaching)
      if (r.kind == "verifies") sink.value(r.from);
    sink.endList().field("status").value(e.field("status")).field("title").value(e.field("title")).endRecord();
  }
  sink.endList();
}

void PlayDesign::diagrams(const model::Model& model, int width, drift::core::emit::ISink& sink) const {
  std::vector<const model::Entity*> drawn;
  for (const auto& p : model.entities())
    if (p.second.kind == model::Kind::Diagram) drawn.push_back(&p.second);
  std::stable_sort(drawn.begin(), drawn.end(), [](const model::Entity* a, const model::Entity* b) {
    return a->location.file != b->location.file ? a->location.file < b->location.file : a->location.line < b->location.line;
  });
  const auto questions = query::QueryFactory::of(model, metamodel_);  // what each diagram takes
  sink.beginList();
  for (const model::Entity* e : drawn) {
    const std::string id = model::Identity(e->id).diagramName();
    const auto kind = e->fields.find("kind");
    const auto include = e->fields.find("include");
    std::string svg, error;
    bool failed = false;
    try {
      svg = render::Drawings::svg(model, metamodel_, look_, id, width);  // as render draws it (DS-470, DS-474)
    } catch (const std::exception& ex) {
      error = ex.what();
      failed = true;
    }
    sink.beginRecord();
    if (failed) sink.field("error").value(error);
    sink.field("file").value(e->location.file).field("id").value(id);
    sink.field("include").value(include == e->fields.end() ? "" : include->second);
    sink.field("kind").value(kind == e->fields.end() ? "class" : kind->second).field("line").integer(e->location.line);
    sink.field("shows").beginList();  // what it takes: a call leads to the diagram of what it calls
    for (const auto& a : questions->ask("shows", id)) sink.value(a.id);
    sink.endList().field("svg").value(svg).endRecord();
  }
  sink.endList();
}

// every walkthrough, each step as the viewer's player plays it (DS-696): the diagram it shows by name, as diagrams
// lists it; the behaviour a sequence step replays, as the scene's walkthrough layer names it; what it lights by
// identity, as a drawing's data-id names it; where its coach points; what it says. Fields in byte order (DS-461).
void PlayDesign::walkthroughs(const model::Model& model, drift::core::emit::ISink& sink) const {
  sink.beginList();
  for (const auto& w : model::Walkthroughs::of(model)) {
    sink.beginRecord().field("name").value(w.name).field("steps").beginList();
    for (const auto& s : w.steps) {
      const model::Entity* shown = s.diagram.empty() ? nullptr : model.find(s.diagram);
      std::string behaviour;
      if (shown && shown->field("kind") == "sequence" && !shown->field("include").empty())
        behaviour = model::Identity(shown->field("include")).sequence(s.scenario).text();
      sink.beginRecord().field("at").value(s.at).field("behaviour").value(behaviour);
      sink.field("diagram").value(s.diagram.empty() ? s.show : model::Identity(s.diagram).diagramName());
      sink.field("focus").beginList();
      for (const auto& f : s.focus) sink.value(f);
      sink.endList().field("highlight").beginList();
      for (const auto& h : s.highlight) sink.value(h);
      sink.endList().field("text").value(s.text).field("title").value(s.title).endRecord();
    }
    sink.endList().field("title").value(w.title).endRecord();
  }
  sink.endList();
}

// what the playground receives for an edit (DS-460): the manual's page, or the design as one document
Outcome PlayDesign::run(const model::Model& model, const Request& request, drift::core::emit::ISink& sink) const {
  if (request.getOr("part", "design") == "manual") {
    manual(request.getOr("topic", ""), sink);
    return {"default"};
  }
  sink.beginRecord().field("artefacts");
  artefacts(model, sink);
  sink.field("diagrams");
  diagrams(model, request.number("width", "0"), sink);
  sink.field("entities").beginList();
  for (const auto& p : model.entities())
    if (!p.second.expected) sink.value(p.first);
  sink.endList().field("locations").beginRecord();  // where each identity is written: where a click on a drawing leads
  for (const auto& p : model.entities()) {
    const auto& at = p.second.location;
    if (p.second.expected || at.file.empty()) continue;
    sink.field(p.first).beginList().value(at.file).integer(at.line).integer(at.endLine > 0 ? at.endLine : at.line).endList();
  }
  sink.endRecord().field("report");
  const check::Report report = check::Report::of(model, metamodel_);
  format::DescriptionFactory::report(report)->describe(sink);  // as ds check --json writes it, one field of the answer
  sink.field("walkthroughs");                                  // what the page plays over the diagrams it draws (DS-696)
  walkthroughs(model, sink);
  sink.endRecord();
  return {"default"};
}

std::unique_ptr<IUseCase> UseCaseFactory::of(const std::string& name) const {
  if (name == "check-design") return std::make_unique<CheckDesign>(metamodel_);
  if (name == "see-design") return std::make_unique<SeeDesign>(metamodel_);
  if (name == "ask-model") return std::make_unique<AskModel>(metamodel_);
  if (name == "hand-model") return std::make_unique<HandModel>(metamodel_);
  if (name == "learn-language") return std::make_unique<LearnLanguage>(metamodel_);
  if (name == "edit-design") return std::make_unique<EditDesign>();
  if (name == "play-design") return std::make_unique<PlayDesign>(metamodel_);
  throw drift::core::emit::NotImplemented("", name, names());
}

std::vector<std::string> UseCaseFactory::names() {
  return {"check-design", "see-design", "ask-model", "hand-model", "learn-language", "edit-design", "play-design"};
}

}  // namespace service
}  // namespace ds
}  // namespace drift
