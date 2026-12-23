#include "drift/ds/app/Commands.hpp"

#include <iostream>

#include "drift/ds/api/History.hpp"
#include "drift/ds/app/GitVersions.hpp"
#include "drift/ds/app/Revision.hpp"

#ifdef _WIN32
#include <io.h>
#define DS_ISATTY(fd) (_isatty(fd) != 0)
#else
#include <unistd.h>
#define DS_ISATTY(fd) (isatty(fd) != 0)
#endif

#include <CLI/CLI.hpp>

#include "drift/core/emit/SinkFactory.hpp"
#include "drift/core/render/Svg.hpp"
#include "drift/core/render/Text.hpp"
#include "drift/ds/app/Disk.hpp"
#include "drift/ds/app/Jobs.hpp"
#include "drift/ds/app/Output.hpp"
#include "drift/ds/format/DescriptionFactory.hpp"
#include "drift/ds/model/Manual.hpp"

namespace drift {
namespace ds {
namespace app {

// ---- check (UC-00001-1) ----------------------------------------------------------------------------------------

std::string CheckCommand::summary() const { return "the findings of a workspace, then the counts of its model"; }

void CheckCommand::declare(CLI::App& sub) {
  sub.add_option("workspace", workspace_, "a directory of .ds files")->required();
  sub.add_option("--with", with_, "another workspace read beside it, a spec of its own; may be given again")->allow_extra_args(false);
  sub.add_flag("--json", json_, "the findings and the counts as JSON");
  sub.add_flag("--all", all_, "every break of a rule its own finding, instead of the first ten and a count of the rest");
  sub.add_option("-j,--jobs", jobs_,
                 "parse this many files at once (default 1, at most the machine's hardware threads); the output is the same")
      ->check(Jobs::validator());
}

service::Outcome CheckCommand::run() const {
  const std::vector<std::string> specs = Disk::specsOf(workspace_, with_);  // the workspace, then each --with
  const std::string why = Disk::whyNotWorkspaces(specs);
  if (!why.empty()) return {"bad-usage", why};  // no workspace to check: the command line is wrong, not the design
  opened_.clear();
  opened_.emplace_back(
      new api::Workspace(api::Workspace::madeFor(metamodel_, Disk::filesOf(specs), api::Output::Findings, "", jobs_, "", "", specs)));
  api::Workspace& workspace = *opened_.back();  // kept as long as the command (DS-1231)
  // the one report of a check, described into the sink of its technology (DS-399): with --json the JSON sink, indented
  // as ds check --json has always printed it (DS-398), else the text sink; the workspace as it was given is where the
  // report says the open coverage is listed (DS-431)
  const auto sink = drift::core::emit::SinkFactory::of(json_ ? "json" : "text", true);
  service::Request request{{{"workspace", workspace_}}};
  request.arguments["every-breach"] = all_ ? "true" : "false";  // every break of a rule its own finding (DS-1140)
  const service::Outcome outcome = workspace.run("check-design", request, *sink);
  Output().write(sink->result(), json_ ? "\n" : "");
  return {outcome.name};  // an error is said by the report, on stdout: ds check has never said it again on stderr
}

// ---- export (UC-00005-1) ---------------------------------------------------------------------------------------

std::string ExportCommand::summary() const { return "the model as JSON: entities, relations, findings and its metamodel"; }

void ExportCommand::declare(CLI::App& sub) {
  sub.add_option("workspace", workspace_, "a directory of .ds files")->required();
  sub.add_option("--with", with_, "another workspace read beside it, a spec of its own; may be given again")->allow_extra_args(false);
  sub.add_option("--tests", tests_,
                 "a JSON file with the tests that cite each verification, {\"verifications\": {\"VER-00001-1\": [\"<file>::<test>\"]}}: "
                 "they are shown "
                 "after the ones it lists");
  sub.add_option("-j,--jobs", jobs_,
                 "parse this many files at once (default 1, at most the machine's hardware threads); the output is the same")
      ->check(Jobs::validator());
}

service::Outcome ExportCommand::run() const {
  const std::vector<std::string> specs = Disk::specsOf(workspace_, with_);  // the workspace, then each --with
  const std::string why = Disk::whyNotWorkspaces(specs);
  if (!why.empty()) return {"no-workspace", why};
  api::CitedTests tests = Disk::testsOf(tests_);  // before the design is read: a file that is no such document says so at once
  opened_.clear();
  opened_.emplace_back(
      new api::Workspace(api::Workspace::madeFor(metamodel_, Disk::filesOf(specs), api::Output::Model, "", jobs_, "", "", specs)));
  api::Workspace& workspace = *opened_.back();  // kept as long as the command (DS-1231)
  workspace.cite(std::move(tests));
  const auto sink =
      drift::core::emit::SinkFactory::json(true);  // indented, as ds export has always printed it; written whole or not at all
  const service::Outcome outcome = workspace.run("hand-model", {}, *sink);
  Output().write(sink->result(), "\n");
  return outcome;
}

// ---- delta match (DS-1037), changes (DS-1099) -----------------------------------------------------------------------------------

std::string DeltaCommand::summary() const {
  return "compare two versions of a design: which element of one is which of the other, and what changed";
}

void DeltaCommand::declare(CLI::App& sub) {
  sub.add_option("action", action_,
                 "match: pair each element of the version before with the one it became; changes: what changed between them, "
                 "and W-REVISION-STALE on an approved artefact changed under its revision")
      ->required()
      ->check(CLI::IsMember({"match", "changes"}));
  sub.add_option("before", before_, "the folder of the version before")->required();
  sub.add_option("after", after_, "the folder of the version after")->required();
  sub.add_option("-j,--jobs", jobs_,
                 "parse and match this many at once (default 1, at most the machine's hardware threads); the output is the same")
      ->check(Jobs::validator());
}

service::Outcome DeltaCommand::run() const {
  const std::vector<std::string> was = Disk::specsOf(before_, {});
  const std::vector<std::string> now = Disk::specsOf(after_, {});
  for (const auto* specs : {&was, &now}) {
    const std::string why = Disk::whyNotWorkspaces(*specs);
    if (!why.empty()) return {"no-workspace", why};
  }
  opened_.clear();  // both kept as long as the command (DS-1231)
  opened_.emplace_back(
      new api::Workspace(api::Workspace::madeFor(metamodel_, Disk::filesOf(was), api::Output::Model, "", jobs_, "", "", was)));
  opened_.emplace_back(
      new api::Workspace(api::Workspace::madeFor(metamodel_, Disk::filesOf(now), api::Output::Model, "", jobs_, "", "", now)));
  const api::Workspace& before = *opened_.front();
  const api::Workspace& after = *opened_.back();
  Output().write(action_ == "changes" ? after.changesFrom(before, before_, after_) : after.matchedFrom(before), "\n");
  return {"default"};
}

// ---- history (DS-1082) -----------------------------------------------------------------------------------------

std::string HistoryCommand::summary() const {
  return "the design's history from git: one page with every box it ever held and its steps replayed, or JSON";
}

void HistoryCommand::declare(CLI::App& sub) {
  sub.add_option("workspace", workspace_, "a directory of .ds files inside a git work tree")->required();
  sub.add_option("range", range_, "<from>..<to>, <from>.. or <to>: the versions read, along the first-parent line (default: all to HEAD)");
  sub.add_option("-f,--format", format_,
                 "html: the last version's viewer with the global map and the replay · json: the lives and ticks · line: the "
                 "viewer's Delta tab's data, JSON lines (the index, then one record per step)")
      ->check(CLI::IsMember({"html", "json", "line"}))
      ->capture_default_str();
  sub.add_option("-o,--output", output_, "write to this file instead of stdout");
  sub.add_option("-j,--jobs", jobs_,
                 "parse this many files and match this many entities at once (default 1, at most the machine's hardware threads); "
                 "the output is the same")
      ->check(Jobs::validator());
}

service::Outcome HistoryCommand::run() const {
  const std::string why = Disk::whyNoWorkspace(workspace_);
  if (!why.empty()) return {"no-workspace", why};
  const GitVersions git(workspace_);
  if (!git.why().empty()) return {"no-history", git.why()};
  std::string from, to = range_;
  if (const size_t dots = range_.find(".."); dots != std::string::npos) {
    from = range_.substr(0, dots);
    to = range_.substr(dots + 2);
  }
  std::vector<Revision> line;
  try {
    line = git.line(from, to);
  } catch (const std::invalid_argument& e) {
    return {"bad-usage", e.what()};
  }
  api::History history(metamodel_, jobs_, format_ == "line");
  // the whole line in three git processes, each version's files read as the walk reaches it (DS-1250)
  git.along(line, [&](const Revision& revision, const api::Files& files) {
    const api::LeftOut left =
        history.add(revision.id, revision.title, revision.author, revision.date, files, {workspace_}, revision.mr, revision.about);
    // a version that changes nothing in the design is no news; one that holds none or does not read is named
    if (left == api::LeftOut::NoFiles)
      std::cerr << "left out " << revision.id.substr(0, 10) << " " << revision.title << ": it holds no .ds file\n";
    if (left == api::LeftOut::Unread)
      std::cerr << "left out " << revision.id.substr(0, 10) << " " << revision.title << ": it does not read: " << history.why() << "\n";
    if (left == api::LeftOut::No && !history.read().empty())  // read without a retired construct (DS-1154)
      std::cerr << "read " << revision.id.substr(0, 10) << " " << revision.title << " " << history.read() << "\n";
  });
  if (history.steps() == 0) return {"no-history", "no version of " + workspace_ + " in that range reads"};
  if (format_ == "json") {
    const Output output(output_);
    if (!output.write(history.json(), "\n")) return {"unwritten", "cannot write " + output_};
    return {"default"};
  }
  if (format_ == "line") {  // the index on the first line, then each step's record on its own (DS-1153)
    std::string text = history.lineIndex() + "\n";
    for (const std::string& step : history.lineSteps()) text += step + "\n";
    const Output output(output_);
    if (!output.write(text, "")) return {"unwritten", "cannot write " + output_};
    return {"default"};
  }
  // the last version's page, as ds render writes it, carrying the boxes' lives: the global map and the replay
  opened_.clear();
  opened_.emplace_back(new api::Workspace(
      api::Workspace::madeFor(metamodel_, history.last(), api::Output::Viewer, "", jobs_, workspace_, "", {workspace_})));
  api::Workspace& last = *opened_.back();  // kept as long as the command (DS-1231)
  service::Request asked{
      {{"format", "html"}, {"workspace", workspace_}, {"title", Disk::titleOf(workspace_) + " · history"}, {"lives", history.lives()}}};
  const auto sink = drift::core::emit::SinkFactory::of("text", false);
  const service::Outcome outcome = last.run("see-design", asked, *sink);
  if (outcome.name != "default") return outcome;
  const Output output(output_);
  if (!output.write(sink->result(), "")) return {"unwritten", "cannot write " + output_};
  return outcome;
}

// ---- render (UC-00002-2) ---------------------------------------------------------------------------------------

std::string RenderCommand::summary() const { return "look at the design: the whole model in the viewer, or one diagram drawn"; }

void RenderCommand::declare(CLI::App& sub) {
  sub.add_option("input", input_, "a workspace, or a render-IR document to draw")->required();
  sub.add_option("--with", with_, "another workspace read beside it, a spec of its own; may be given again")->allow_extra_args(false);
  sub.add_option("-j,--jobs", jobs_,
                 "parse this many files at once (default 1, at most the machine's hardware threads); the output is the same")
      ->check(Jobs::validator());
  sub.add_option("diagram", diagram_, "a diagram: the viewer opens framed on it, or it is drawn alone");
  sub.add_option("-f,--format", format_,
                 "html: the viewer · report: every requirement and diagram in one page · csv, md: the requirements a diagram shows, "
                 "or all, as CSV or a Markdown table · json: its scene · svg, text, cells: a diagram drawn · ir, layout: its data")
      ->check(CLI::IsMember({"html", "report", "csv", "md", "json", "svg", "text", "cells", "ir", "layout"}))
      ->capture_default_str();
  sub.add_option("-w,--width", width_, "wrap the drawing: columns for text and cells, pixels for svg")->check(CLI::PositiveNumber);
  sub.add_option("-o,--output", output_, "write to this file instead of stdout");
  auto* embed = sub.add_flag("--embed", embed_, "html as an <iframe> carrying the page, to paste into any HTML document");
  sub.add_option("--height", height_, "the height of the embedded frame, in pixels")
      ->check(CLI::PositiveNumber)
      ->needs(embed)
      ->capture_default_str();
  sub.add_option("--css", css_, "a stylesheet over the viewer's; it may redefine its colour and font variables")->check(CLI::ExistingFile);
  sub.add_option("--tests", tests_,
                 "a JSON file with the tests that cite each verification, {\"verifications\": {\"VER-00001-1\": [\"<file>::<test>\"]}}: "
                 "they are shown "
                 "after the ones it lists");
}

service::Outcome RenderCommand::run() const {
  if (!Disk::isDirectory(input_)) return document();                    // a render-IR document someone else produced
  const std::vector<std::string> specs = Disk::specsOf(input_, with_);  // the workspace, then each --with
  const std::string why = Disk::whyNotWorkspaces(specs);
  if (!why.empty()) return {"no-workspace", why};
  // the viewer shows the findings and what every step derives; a drawing, only what it draws (DS-376)
  // the report and its tables read the whole as well (DS-197, DS-195)
  const bool viewer = format_ == "html" || format_ == "json" || format_ == "report" || format_ == "csv" || format_ == "md";
  api::CitedTests tests = Disk::testsOf(tests_);
  opened_.clear();
  opened_.emplace_back(new api::Workspace(api::Workspace::madeFor(
      metamodel_, Disk::filesOf(specs), viewer ? api::Output::Viewer : api::Output::Drawing, diagram_, jobs_, input_, "", specs)));
  api::Workspace& workspace = *opened_.back();  // kept as long as the command (DS-1231)
  workspace.cite(std::move(tests));
  if (!viewer && diagram_.empty()) return {"bad-usage", "which diagram? ds query " + input_ + " diagrams lists them"};
  // every format is see-design's (DS-474): the structure in JSON, the scene and the IR indented for a reader and a
  // layout and its cells compact, a line after (DS-398); a drawing in svg or text and the page in the text sink, as
  // they are drawn, with no text between (DS-458)
  const bool structure = format_ == "json" || format_ == "ir" || format_ == "layout" || format_ == "cells";
  const auto sink = drift::core::emit::SinkFactory::of(structure ? "json" : "text", format_ == "json" || format_ == "ir");
  const service::Outcome outcome = workspace.run("see-design", request(), *sink);
  if (outcome.name != "default") return outcome;  // no diagram, or one that did not read whole: said, nothing written
  return written(sink->result(), structure ? "\n" : "", outcome);
}

service::Request RenderCommand::request() const {
  service::Request asked{{{"format", format_},
                          {"diagram", diagram_},
                          {"width", std::to_string(width_)},
                          {"color", DS_ISATTY(1) ? "true" : "false"},
                          {"workspace", input_},
                          {"whole", "true"}}};
  if (format_ == "html" || format_ == "report") {  // a page: titled after the workspace, a reader's stylesheet over the viewer's
    asked.arguments["title"] = Disk::titleOf(input_);
    asked.arguments["css"] = css_.empty() ? "" : Disk::read(css_);
    asked.arguments["embed"] = embed_ ? "true" : "false";
    asked.arguments["height"] = std::to_string(height_);
  }
  return asked;
}

service::Outcome RenderCommand::document() const {
  if (!Disk::readable(input_)) return {"no-workspace", "cannot read " + input_ + ": neither a workspace nor a render-IR document"};
  const std::string doc = Disk::read(input_);
  if (format_ == "html" || format_ == "json")
    return {"bad-usage", "a render-IR document draws as svg, text, cells or layout; the viewer needs a workspace"};
  if (format_ == "report" || format_ == "csv" || format_ == "md")  // DS-197, DS-195
    return {"bad-usage", "a render-IR document draws as svg, text, cells or layout; the " +
                             std::string(format_ == "report" ? "report" : "requirements table") + " needs a workspace"};
  if (format_ == "ir") return written(doc, "", {"default"});  // the IR as it came
  // read once, here where the text arrives (DS-458): what draws it is handed the document
  return written(draw(drift::core::render::IrDocument::parse(doc)), "", {"default"});
}

// a render-IR document is drawn here, the one drawing the command line makes itself, since it has no workspace: its
// layout and its cells described in compact JSON, a line after (DS-398); a drawing in svg or text as render draws it,
// each handed the document (DS-458)
std::string RenderCommand::draw(const drift::core::render::IrDocument& ir) const {
  if (format_ == "layout" || format_ == "cells") {
    const auto sink = drift::core::emit::SinkFactory::json(false);
    const auto description =
        format_ == "layout" ? format::DescriptionFactory::layout(ir, look_, width_) : format::DescriptionFactory::cells(ir, look_, width_);
    description->describe(*sink);
    return sink->result() + "\n";
  }
  if (format_ == "svg") return drift::core::render::Svg(look_.theme(), look_.notation()).render(ir, width_);
  return drift::core::render::Text(look_.theme(), look_.notation()).render(ir, DS_ISATTY(1), width_);
}

service::Outcome RenderCommand::written(const std::string& text, const std::string& end, const service::Outcome& outcome) const {
  const Output output(output_);
  if (!output.write(text, end)) return {"unwritten", "cannot write " + output_};
  return outcome;
}

// ---- query (UC-00004-1) ----------------------------------------------------------------------------------------

std::string QueryCommand::summary() const { return "ask the model: " + model::Manual::usage(); }

void QueryCommand::declare(CLI::App& sub) {
  sub.add_option("workspace", workspace_, "a directory of .ds files")->required();
  sub.add_option("--with", with_, "another workspace read beside it, a spec of its own; may be given again")->allow_extra_args(false);
  sub.add_option("question", question_, "what to ask")->required();
  sub.add_option("-j,--jobs", jobs_,
                 "parse this many files at once (default 1, at most the machine's hardware threads); the output is the same")
      ->check(Jobs::validator());
  std::string takes = "what it is asked about:";  // each question's, from the manual's table the query reads (DS-436, DS-474)
  for (const auto& q : model::Manual::questions()) takes += "\n  " + q.name + ": " + q.takes;
  sub.add_option("subject", subject_, takes);
  sub.add_flag("--json", json_, "answer as JSON");
}

service::Outcome QueryCommand::run() const {
  const std::vector<std::string> specs = Disk::specsOf(workspace_, with_);  // the workspace, then each --with
  const std::string why = Disk::whyNotWorkspaces(specs);
  if (!why.empty()) return {"no-workspace", why};
  // made for this question about this subject: it checks only what the question reads (DS-932)
  opened_.clear();
  opened_.emplace_back(new api::Workspace(
      api::Workspace::madeFor(metamodel_, Disk::filesOf(specs), api::Output::Answers, subject_, jobs_, "", question_, specs)));
  api::Workspace& workspace = *opened_.back();  // kept as long as the command (DS-1231)
  // the answers (DS-126), described into the sink of their technology (DS-399): with --json the JSON sink (DS-398),
  // else the text sink
  const auto sink = drift::core::emit::SinkFactory::of(json_ ? "json" : "text", false);
  const service::Outcome outcome = workspace.run("ask-model", {{{"question", question_}, {"subject", subject_}}}, *sink);
  const std::string answers = sink->result();
  // asked for JSON, the error is an answer too; as text, it is only said, on stderr
  if (outcome.name == "default" || json_) Output().write(answers, json_ ? "\n" : "");
  return outcome;
}

// ---- manual (UC-00006-1) ---------------------------------------------------------------------------------------

std::string ManualCommand::summary() const { return "this manual: how each kind is written, what each finding means, the commands"; }

void ManualCommand::declare(CLI::App& sub) {
  sub.add_option("topic", topic_, "a kind (class, sequence...), a finding code, commands, annotations or codes");
  sub.add_flag("--json", json_, "the page as JSON");
}

service::Outcome ManualCommand::run() const {
  // the manual is in the tool: the workspace holds no design, and learn-language reads none
  api::Workspace workspace = api::Workspace::madeFor(metamodel_, {});
  // the page as it is printed, in the text sink, or as JSON, indented, in the JSON sink (DS-397)
  const auto sink = drift::core::emit::SinkFactory::of(json_ ? "json" : "text", true);
  const service::Outcome outcome = workspace.run("learn-language", {{{"topic", topic_}}}, *sink);
  if (outcome.name == "default") Output().write(sink->result(), json_ ? "\n" : "");
  return outcome;
}

std::string SkillCommand::summary() const { return "a skill on how to use ds, made from this manual: printed, or installed for an agent"; }

void SkillCommand::declare(CLI::App& sub) {
  sub.require_subcommand(1);
  sub.add_subcommand("print", "the skill on stdout, for the agent to put where it decides");
  install_ = sub.add_subcommand(
      "install", "the skill written as SKILL.md, in ~/.claude/skills/driftspec unless --dir says; one already there is replaced");
  install_->add_option("--dir", dir_, "the folder SKILL.md is written in, made when it is missing");
}

service::Outcome SkillCommand::run() const {
  // the skill is the manual's page: learn-language gives it over no design, as ds manual skill prints it
  api::Workspace workspace = api::Workspace::madeFor(metamodel_, {});
  const auto sink = drift::core::emit::SinkFactory::of("text", true);
  const service::Outcome outcome = workspace.run("learn-language", {{{"topic", "skill"}}}, *sink);
  if (outcome.name != "default") return outcome;
  if (!install_->parsed()) {
    Output().write(sink->result());
    return outcome;
  }
  std::string dir = dir_;
  if (dir.empty()) {
    const std::string home = Disk::home();
    if (home.empty()) return {"bad-usage", "no home folder to install the skill in (HOME is not set): say where with --dir"};
    dir = Disk::inside(Disk::inside(Disk::inside(home, ".claude"), "skills"), "driftspec");
  }
  const std::string file = Disk::inside(dir, "SKILL.md");  // the system's own separator: never ...\\skills/SKILL.md (DS-915)
  if (!Disk::makeFolder(dir) || !Output(file).write(sink->result())) return {"unwritten", "cannot write " + file};
  Output().write(file + "\n");  // where it went, for the agent or the person who asked
  return outcome;
}

}  // namespace app
}  // namespace ds
}  // namespace drift
