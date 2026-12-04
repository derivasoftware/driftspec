#include "drift/ds/api/Api.hpp"

#include <regex>
#include <set>
#include <sstream>
#include <tuple>
#include <vector>

#include "drift/core/emit/SinkFactory.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Report.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/format/DescriptionFactory.hpp"
#include "drift/ds/model/Identity.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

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

namespace {

// The place an error names, "in a module": what follows its quoted text, up to a list of what the place takes.
std::string placeIn(const std::string& detail) {
  const std::size_t open = detail.find('`');
  const std::size_t close = open == std::string::npos ? std::string::npos : detail.find('`', open + 1);
  if (close == std::string::npos || close + 2 > detail.size()) return "";
  const std::string rest = detail.substr(close + 2);
  return rest.substr(0, rest.find_first_of(";,"));
}

// What the place of an error takes, as its message lists it after "; it takes ".
std::set<std::string> takenIn(const std::string& detail) {
  std::set<std::string> out;
  const std::size_t list = detail.find("; it takes ");
  if (list == std::string::npos) return out;
  std::stringstream takes(detail.substr(list + 11));
  for (std::string word; std::getline(takes, word, ',');) {
    word.erase(0, word.find_first_not_of(' '));
    out.insert(word);
  }
  return out;
}

// The first word of what an error found unexpected: "dataclass" in "unexpected `dataclass Box {`".
std::string firstWord(const std::string& detail) {
  const std::size_t open = detail.find('`');
  if (open == std::string::npos) return "";
  const std::string text = detail.substr(open + 1);
  return text.substr(0, text.find_first_of(" (`"));
}

// The word a misspelt opener starts with, as in "unexpected `clas Shelf {`": a word and a name, then a brace, where the
// word is none of those the place takes. Empty for any other error.
std::string misspeltOpener(const std::string& detail) {
  static const std::regex opener(R"(^unexpected `([a-z]+) [A-Za-z_][A-Za-z0-9_-]* \{`)");
  std::smatch m;
  if (!std::regex_search(detail, m, opener)) return "";
  const std::set<std::string> takes = takenIn(detail);
  return takes.empty() || takes.count(m[1].str()) ? "" : m[1].str();
}

// From the line of a block's opening brace: the line where that block closes, and the line where the block around it
// closes. Braces in a comment or in quotes are not counted; 0 where the text ends first.
std::pair<int, int> blockEnds(const std::string& text, int line) {
  std::pair<int, int> ends{0, 0};
  int depth = 0, at = 1;
  bool quoted = false, comment = false, opened = false;
  for (std::size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (c == '\n') {
      ++at;
      comment = false;
      continue;
    }
    if (at < line || comment) continue;
    if (c == '"') quoted = !quoted;
    if (quoted) continue;
    if (c == '/' && i + 1 < text.size() && text[i + 1] == '/') {
      comment = true;
    } else if (c == '{') {
      ++depth;
      opened = true;
    } else if (c == '}' && opened) {
      if (--depth == 0 && ends.first == 0) ends.first = at;
      if (depth < 0) {
        ends.second = at;
        return ends;
      }
    }
  }
  return ends;
}

}  // namespace

std::vector<drift::core::parse::FileError> Api::independentErrors(const std::vector<drift::core::parse::FileError>& errors,
                                                                  const std::string& text) {
  const auto starts = [](const std::string& text, const char* prefix) { return text.rfind(prefix, 0) == 0; };
  std::vector<drift::core::parse::FileError> out;
  // a misspelt opener (DS-875, NEW-25): until the block around it closes, what the parser then reads only echoes it:
  // what is in the block it never saw, what it places elsewhere, and a line that starts with a word the place takes
  int blockEnd = 0, aroundEnd = 0;
  std::string place;
  std::set<std::string> takes;
  for (const auto& e : errors) {
    if (!out.empty() && e.line <= aroundEnd && (e.line <= blockEnd || placeIn(e.detail) != place || takes.count(firstWord(e.detail))))
      continue;
    if (!misspeltOpener(e.detail).empty()) {
      std::tie(blockEnd, aroundEnd) = blockEnds(text, e.line);
      place = placeIn(e.detail);
      takes = takenIn(e.detail);
    }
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

check::Selection Api::stepsFor(Output output, const model::Model& bound, const std::string& diagram) {
  if (output != Output::Drawing) return check::Selection::every();  // findings, the model, answers and the viewer read all
  // a drawing shows relations, calls and couplings, and stereotypes; it reads no finding, coverage, escape or breach
  const check::Selection drawing = check::Selection::of({check::Step::Linker, check::Step::Behaviour, check::Step::Derivation});
  // a table written as rows and columns is the answers of its rules (DS-268): they are computed for it
  return bound.formulas().count(model::Identity::ofDiagram(diagram).text()) ? drawing.with(check::Step::Rules) : drawing;
}

model::Model Api::load(const std::vector<drift::core::parse::ParsedFile>& files, Output output, const std::string& diagram) const {
  Bound b = bound(files);
  const check::Selection selection = stepsFor(output, b.model, diagram);
  return checked(std::move(b), selection);
}

Bound Api::bound(const std::vector<drift::core::parse::ParsedFile>& files) const {
  model::Model model(metamodel_);
  bind::Binder binder(model, metamodel_);
  std::set<std::string> broken;
  for (const auto& parsed : files) {
    if (parsed.hasEncodingError) {  // read no further: said once, at its first byte that is not UTF-8 (DS-411)
      broken.insert(parsed.path);
      model.report(metamodel_.finding(model::Code::E_ENCODING, "the file is not UTF-8: " + parsed.errorDetail + "; nothing of it is read",
                                      {parsed.path, parsed.errorLine, parsed.errorColumn}));
    }
    if (parsed.hasSyntaxErrors) {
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
          model.report(metamodel_.finding(model::Code::E_SYNTAX, "the file does not parse" + detail, {parsed.path, e.line, e.column}));
        }
      }
    }
    binder.bind(parsed);  // a file that is not UTF-8 has the empty tree: nothing of it is bound
  }
  return {std::move(model), binder.notes(), std::move(broken)};
}

model::Model Api::checked(Bound bound, const check::Selection& selection) const {
  // only the steps asked for (DS-376, DS-408), held as the IChecker it is (DS-404, DS-425)
  check::CheckerFactory::make(bound.model, metamodel_, selection)->run(bound.notes);
  // what a file that does not parse, or is not UTF-8, leaves out of the model comes back as findings that only echo
  // the cut: the rest of that file, and every name now declared nowhere. They go until the file is read whole (DS-304,
  // DS-411)
  bound.model.withdrawEchoes(bound.broken);
  bound.model.sortFindings();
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
