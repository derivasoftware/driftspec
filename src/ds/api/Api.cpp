#include "drift/ds/api/Api.hpp"

#include <map>
#include <optional>
#include <set>
#include <vector>

#include "drift/core/emit/SinkFactory.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/core/parse/TreeReader.hpp"
#include "drift/ds/api/EchoOfAMisspelling.hpp"
#include "drift/ds/api/SyntaxHint.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Report.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/format/DescriptionFactory.hpp"
#include "drift/ds/model/Identity.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/parse/Field.hpp"
#include "drift/ds/service/UseCases.hpp"

namespace drift {
namespace ds {
namespace api {

// A name is ASCII letters, digits, _ and - (the grammar's NAME): where a file stops at a letter that is none of them, the
// letter is what to change, and the parser's detail alone does not say so (DS-620, audit SIN-16)
std::string Api::nonAsciiAt(const std::string& text, int line, int column) {
  std::size_t at = 0;
  for (int n = 1; n < line && at != std::string::npos; ++n) {
    at = text.find('\n', at);
    if (at != std::string::npos) ++at;
  }
  if (at == std::string::npos || column < 1) return "";
  at += static_cast<std::size_t>(column - 1);  // the column counts bytes
  if (at >= text.size() || static_cast<unsigned char>(text[at]) < 0x80) return "";
  std::size_t end = at + 1;  // the bytes that continue it, 10xxxxxx
  while (end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) ++end;
  return text.substr(at, end - at);
}

std::vector<drift::core::parse::FileError> Api::independentErrors(const std::vector<drift::core::parse::FileError>& errors,
                                                                  const std::string& text) {
  const auto starts = [](const std::string& text, const char* prefix) { return text.rfind(prefix, 0) == 0; };
  std::vector<drift::core::parse::FileError> out;
  std::optional<EchoOfAMisspelling> echo;  // after a misspelt opener, what only echoes it (DS-875, NEW-25)
  for (const auto& e : errors) {
    if (!out.empty() && echo && echo->echoes(e)) continue;
    if (auto opener = EchoOfAMisspelling::of(e, text)) echo = opener;
    // a brace after an earlier error, left over or used up, is that error's: the block it broke, closing
    if (!out.empty() && (starts(e.detail, "unexpected `}`") || starts(e.detail, "missing `}`"))) continue;
    if (!out.empty() && out.back().line == e.line) {
      // one line, one mistake: what it found unexpected says more than what it had to insert
      if (starts(out.back().detail, "missing") && starts(e.detail, "unexpected")) out.back() = e;
      continue;
    }
    out.push_back(e);
  }
  return out;
}

// The block a file leaves open, read from its indentation (CST-00007-1: braces enclose one thing per line, a
// closing brace at the indentation of the line that opened it): the first line that opens a block and is
// followed, before its brace, by a line written at its own indentation or outside it. Empty when every block
// closes where it should, or when the file is not written that way (DS-304).
Unclosed Api::unclosedBlock(const std::string& text) {
  struct Open {
    std::size_t indent;
    int line;
    std::string opener;
  };
  std::vector<Open> open;
  std::size_t from = 0;
  for (int n = 1; from <= text.size(); ++n) {
    std::size_t to = text.find('\n', from);
    if (to == std::string::npos) to = text.size();
    std::string line = text.substr(from, to - from);
    from = to + 1;
    const auto comment = line.find("//");
    if (comment != std::string::npos) line.erase(comment);
    const std::size_t indent = line.find_first_not_of(' ');
    if (indent == std::string::npos) continue;
    const std::size_t end = line.find_last_not_of(" \t\r");
    const std::string body = line.substr(indent, end - indent + 1);
    if (body[0] == '}') {
      if (open.empty() || open.back().indent != indent) return {};  // not written the way the heuristic reads
      open.pop_back();
    } else if (!open.empty() && indent <= open.back().indent) {
      return {open.back().line, n, open.back().opener};
    }
    if (body.back() == '{' && body.size() > 1) open.push_back({indent, n, body});
  }
  return {};
}

check::Selection Api::stepsFor(Output output, const model::Model& bound, const std::string& diagram, const std::string& question) {
  // the answers of one question: what that question reads, the same choice its use case makes (DS-932)
  if (output == Output::Answers && !question.empty()) return service::AskModel::stepsOf(bound, question, diagram);
  if (output != Output::Drawing) return check::Selection::every();  // findings, the model, answers and the viewer read all
  // a drawing shows relations, calls and couplings, and stereotypes; it reads no finding, coverage or breach
  check::Selection drawing = check::Selection::of({check::Step::Linker, check::Step::Behaviour, check::Step::Derivation});
  // a sequence drawn along a handler reads which steps can fail so (DS-836)
  const model::Entity* drawn = bound.find(model::Identity::ofDiagram(diagram).text());
  const std::string kind = drawn ? drawn->field("kind") : "";
  if (kind == "sequence" || kind == "tour") drawing = drawing.with(check::Step::Failures);
  // a table written as rows and columns is the answers of its rules (DS-268): they are computed for it
  return bound.formulas().count(model::Identity::ofDiagram(diagram).text()) ? drawing.with(check::Step::Rules) : drawing;
}

model::Model Api::load(const std::vector<drift::core::parse::ParsedFile>& files, Output output, const std::string& diagram) const {
  Bound b = bound(files);
  const check::Selection selection = stepsFor(output, b.model, diagram);
  return checked(std::move(b), selection);
}

int Api::tooDeepAt(const drift::core::parse::ParsedFile& file) {
  // walked with a cursor, so the depth costs no stack. A level is a block: a named node that ends in its own }, so a
  // class and its body, which end at the same }, are one (the Owner, 2026-12-04: more than 400 levels is refused)
  TSTreeCursor cursor = ts_tree_cursor_new(ts_tree_root_node(file.tree.get()));
  const std::string& text = file.text;
  std::vector<uint32_t> ends;  // where each node around the cursor ends
  std::vector<bool> counted;   // whether each node from the root down to the cursor's is a block
  int blocks = 0;
  int line = 0;
  const auto enter = [&](TSNode node) {  // the cursor is on `node`, a child of the node that ends at ends.back()
    const uint32_t end = ts_node_end_byte(node);
    const bool block = ts_node_is_named(node) && end > ts_node_start_byte(node) && end <= text.size() && text[end - 1] == '}' &&
                       (ends.empty() || end != ends.back());
    counted.push_back(block);
    if (block && ++blocks > kDeepest) line = static_cast<int>(ts_node_start_point(node).row) + 1;
  };
  enter(ts_tree_cursor_current_node(&cursor));
  for (bool more = true; more && line == 0;) {
    // a block is written with two characters at least: a node shorter than the blocks left is not walked
    const TSNode node = ts_tree_cursor_current_node(&cursor);
    const bool mayReach = ts_node_end_byte(node) - ts_node_start_byte(node) >= static_cast<uint32_t>(kDeepest - blocks);
    if (mayReach && ts_tree_cursor_goto_first_child(&cursor)) {
      ends.push_back(ts_node_end_byte(node));
      enter(ts_tree_cursor_current_node(&cursor));
      continue;
    }
    for (;;) {
      blocks -= counted.back() ? 1 : 0;
      counted.pop_back();
      if (ts_tree_cursor_goto_next_sibling(&cursor)) {
        enter(ts_tree_cursor_current_node(&cursor));
        break;
      }
      more = ts_tree_cursor_goto_parent(&cursor);
      if (!more) break;
      ends.pop_back();
    }
  }
  ts_tree_cursor_delete(&cursor);
  return line;
}

// read before anything is bound, at the top of the file only
std::vector<std::string> Api::topPackagesOf(const drift::core::parse::ParsedFile& parsed) {
  std::vector<std::string> tops;
  if (!parsed.tree) return tops;
  const drift::core::parse::TreeReader reader(parsed);
  const TSNode root = ts_tree_root_node(parsed.tree.get());
  const uint32_t count = ts_node_named_child_count(root);
  for (uint32_t i = 0; i < count; ++i) {
    const TSNode node = ts_node_named_child(root, i);
    if (!drift::core::parse::TreeReader::is(node, "package")) continue;
    std::string top = reader.fieldText(node, parse::Field::name);
    const uint32_t parts = ts_node_named_child_count(node);
    for (uint32_t j = 0; j < parts; ++j) {
      const TSNode part = ts_node_named_child(node, j);
      if (!drift::core::parse::TreeReader::is(part, "package_prefix")) continue;
      top = reader.textOf(part);
      top = top.substr(0, top.find('@'));
      break;
    }
    if (!top.empty()) tops.push_back(top);
  }
  return tops;
}

bool Api::breaksSyntax(const drift::core::parse::ParsedFile& file) { return file.hasSyntaxErrors || tooDeepAt(file) > 0; }

Bound Api::bound(const std::vector<drift::core::parse::ParsedFile>& files, const std::vector<std::string>& specs) const {
  return boundWith(files, specs, nullptr);
}

Bound Api::bound(const std::vector<drift::core::parse::ParsedFile>& files, const std::vector<std::string>& specs,
                 bind::Fragments& fragments) const {
  return boundWith(files, specs, &fragments);
}

Bound Api::boundWith(const std::vector<drift::core::parse::ParsedFile>& files, const std::vector<std::string>& specs,
                     bind::Fragments* fragments) const {
  model::Model model(metamodel_, names_);
  std::map<std::string, std::vector<std::string>> tops;
  for (const auto& parsed : files) tops[parsed.path] = topPackagesOf(parsed);
  model.readFrom(model::Specs::of(specs, tops));
  if (fragments) fragments->begin(model.specs());
  bind::Binder binder(model, metamodel_);
  std::set<std::string> broken;
  for (const auto& parsed : files) {
    if (parsed.hasEncodingError) {  // read no further: said once, at its first byte that is not UTF-8 (DS-411)
      broken.insert(parsed.path);
      model.report(metamodel_.finding(model::Code::E_ENCODING, "the file is not UTF-8: " + parsed.errorDetail + "; nothing of it is read",
                                      {parsed.path, parsed.errorLine, parsed.errorColumn}));
    }
    if (parsed.hasSyntaxErrors) {  // what gives E-SYNTAX here, and the depth below, is what Api::breaksSyntax says (DS-1248)
      broken.insert(parsed.path);
      const Unclosed u = unclosedBlock(parsed.text);
      if (u.line > 0 && u.line <= parsed.errorLine) {  // a lost brace: say which block, where it opens
        model.report(metamodel_.finding(
            model::Code::E_SYNTAX,
            "the file does not parse: `" + u.opener + "` is not closed; line " + std::to_string(u.until) + " is written outside it",
            {parsed.path, u.line, 1}));
      } else {
        // each mistake of the file, where it is; what only echoes one of them is left out (DS-654)
        std::vector<drift::core::parse::FileError> errors = independentErrors(parsed.errors, parsed.text);
        if (errors.empty()) errors.push_back({parsed.errorLine, parsed.errorColumn, parsed.errorDetail});
        for (const auto& e : errors) {
          std::string detail = e.detail.empty() ? "" : ": " + e.detail;
          const std::string letter = nonAsciiAt(parsed.text, e.line, e.column);  // DS-620
          if (!letter.empty()) detail += "; a name is written in ASCII letters, digits, _ and -, and " + letter + " is not one";
          if (letter.empty()) {
            // stopped at the brace that opens a block: the mistake is the first line inside it, in that block (M39, DS-877)
            if (const auto in = SyntaxHint::insideTheBlock(parsed.text, e.line, e.column, metamodel_)) {
              model.report(metamodel_.finding(model::Code::E_SYNTAX,
                                              "the file does not parse: unexpected `" + in->written + "` " + in->place +
                                                  SyntaxHint::of(parsed.text, in->line, in->place),
                                              {parsed.path, in->line, in->column}));
              continue;
            }
            detail += SyntaxHint::of(parsed.text, e.line, e.detail);  // DS-853
          }
          model.report(metamodel_.finding(model::Code::E_SYNTAX, "the file does not parse" + detail, {parsed.path, e.line, e.column}));
        }
      }
    }
    const int deep = tooDeepAt(parsed);
    if (deep > 0) {  // read no further: what reads a tree calls itself at each level, on whatever stack its caller has (DS-827)
      broken.insert(parsed.path);
      model.report(metamodel_.finding(model::Code::E_SYNTAX,
                                      "the file nests more than " + std::to_string(kDeepest) + " levels deep here; nothing of it is read",
                                      {parsed.path, deep, 1}));
      continue;
    }
    if (!fragments) {
      binder.bind(parsed);  // a file that is not UTF-8 has the empty tree: nothing of it is bound
      continue;
    }
    // written again where its fragment stands for binding it here, in the same place of the pass; else bound (DS-1255)
    const std::string spec = model.specs().specOf(parsed.path);
    std::optional<bind::Fragment> held = fragments->take(parsed.path, spec);
    if (held && held->holds(parsed, model)) {
      binder.replay(*held);
      fragments->keep(parsed.path, spec, std::move(*held), true);
      continue;
    }
    bind::Fragment made(parsed, model.sharedNames());
    binder.bind(parsed, &made);
    fragments->keep(parsed.path, spec, std::move(made), false);
  }
  if (fragments) fragments->end();
  return {std::move(model), binder.takeNotes(), std::move(broken)};  // the binder ends here: its notes move (DS-885)
}

model::Model Api::checked(Bound bound, const check::Selection& selection) const {
  // only the steps asked for (DS-376, DS-408), held as the IChecker it is (DS-404, DS-425)
  check::CheckerFactory::make(bound.model, metamodel_, selection)->run(bound.notes);
  // what a file that does not parse, or is not UTF-8, leaves out of the model comes back as findings that only echo
  // the cut: the rest of that file, and every name now declared nowhere. They go until the file is read whole (DS-304,
  // DS-411)
  bound.model.withdrawEchoes(bound.broken);
  bound.model.sortFindings();
  bound.model.orderRelations();  // what the steps related, resolved, derived: in no file's order (DS-349)
  return std::move(bound.model);
}

std::string Api::report(const model::Model& model, bool pretty) const {
  // the one report of a check (DS-120), its description written into the JSON sink asked for here (DS-397, DS-398)
  const check::Report report = check::Report::of(model, metamodel_);
  const auto sink = drift::core::emit::SinkFactory::json(pretty);
  format::DescriptionFactory::report(report)->describe(*sink);
  return sink->result();
}

// the text functions of the command line's contract: a workspace loaded for one question (DS-173), its use case run
// into the JSON sink taken here (DS-459); the drawings and the page are writers, not descriptions, until DS-400
std::string Api::check(const Files& files) const { return described("check-design", files); }

std::string Api::exportModel(const Files& files) const { return described("hand-model", files); }

std::string Api::described(const std::string& useCase, const Files& files) const {
  const service::UseCaseFactory useCases(metamodel_);
  Workspace workspace(useCases);
  workspace.reload(files);
  const auto sink = drift::core::emit::SinkFactory::json(false);
  workspace.run(useCase, {}, *sink);
  return sink->result();
}

std::string Api::render(const Files& files, const std::string& diagram, const std::string& format, int width) const {
  // the format named, as the workspace draws it: svg, text, cells, layout or the IR, and NotImplemented for any other
  // (DS-453); loaded with the steps the drawing reads (DS-376)
  return Workspace::madeFor(metamodel_, files, Output::Drawing, diagram).render(diagram, format, width);
}

std::string Api::page(const Files& files, const std::string& title, const std::vector<std::string>& focus) const {
  return Workspace::madeFor(metamodel_, files, Output::Viewer).page(title, focus);
}

std::string Api::severities() const {
  const auto sink = drift::core::emit::SinkFactory::json(false);  // asked for here, at the engine's edge (DS-397)
  sink->beginList();
  for (const auto& s : metamodel_.severities())
    sink->beginRecord()
        .field("editor")
        .value(s.editor)
        .field("fails")
        .boolean(s.fails)
        .field("keptApart")
        .boolean(s.keptApart)
        .field("name")
        .value(s.name)
        .endRecord();
  sink->endList();
  return sink->result();
}

std::string Api::expectedAt(const std::string& text, int line, int column) {
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  const auto sink = drift::core::emit::SinkFactory::json(false);
  sink->beginList();
  for (const auto& word : parser.expectedAt(text, line, column)) sink->value(word);
  sink->endList();
  return sink->result();
}

}  // namespace api
}  // namespace ds
}  // namespace drift
