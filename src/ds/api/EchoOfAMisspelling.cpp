#include "drift/ds/api/EchoOfAMisspelling.hpp"

#include <regex>
#include <sstream>
#include <utility>

namespace drift {
namespace ds {
namespace api {

EchoOfAMisspelling::EchoOfAMisspelling(int blockEnd, int aroundEnd, std::string place, std::set<std::string> takes)
    : blockEnd_(blockEnd), aroundEnd_(aroundEnd), place_(std::move(place)), takes_(std::move(takes)) {}

std::optional<EchoOfAMisspelling> EchoOfAMisspelling::of(const drift::core::parse::FileError& opener, const std::string& text) {
  if (misspeltWord(opener.detail).empty()) return std::nullopt;
  const auto [blockEnd, aroundEnd] = blockEnds(text, opener.line);
  return EchoOfAMisspelling(blockEnd, aroundEnd, placeIn(opener.detail), takenIn(opener.detail));
}

bool EchoOfAMisspelling::echoes(const drift::core::parse::FileError& e) const {
  // until the block around the opener closes: what is in the block the parser never saw, what it places elsewhere, and
  // a line that starts with a word the place takes
  return e.line <= aroundEnd_ && (e.line <= blockEnd_ || placeIn(e.detail) != place_ || takes_.count(firstWord(e.detail)) > 0);
}

// The place an error names, "in a module": what follows its quoted text, up to a list of what the place takes.
std::string EchoOfAMisspelling::placeIn(const std::string& detail) {
  const std::size_t open = detail.find('`');
  const std::size_t close = open == std::string::npos ? std::string::npos : detail.find('`', open + 1);
  if (close == std::string::npos || close + 2 > detail.size()) return "";
  const std::string rest = detail.substr(close + 2);
  return rest.substr(0, rest.find_first_of(";,"));
}

// What the place of an error takes, as its message lists it after "; it takes ".
std::set<std::string> EchoOfAMisspelling::takenIn(const std::string& detail) {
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
std::string EchoOfAMisspelling::firstWord(const std::string& detail) {
  const std::size_t open = detail.find('`');
  if (open == std::string::npos) return "";
  const std::string text = detail.substr(open + 1);
  return text.substr(0, text.find_first_of(" (`"));
}

// The word a misspelt opener starts with, as in "unexpected `clas Shelf {`": a word and a name, then a brace, where the
// word is none of those the place takes. Empty for any other error.
std::string EchoOfAMisspelling::misspeltWord(const std::string& detail) {
  static const std::regex opener(R"(^unexpected `([a-z]+) [A-Za-z_][A-Za-z0-9_-]* \{`)");
  std::smatch m;
  if (!std::regex_search(detail, m, opener)) return "";
  const std::set<std::string> takes = takenIn(detail);
  return takes.empty() || takes.count(m[1].str()) ? "" : m[1].str();
}

// From the line of a block's opening brace: the line where that block closes, and the line where the block around it
// closes. Braces in a comment or in quotes are not counted; 0 where the text ends first.
std::pair<int, int> EchoOfAMisspelling::blockEnds(const std::string& text, int line) {
  std::pair<int, int> ends{0, 0};
  int depth = 0, at = 1;
  bool quoted = false, comment = false, opened = false;
  for (std::size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (c == '\n') {  // a comment and a string end with their line: the language has no escaped quote (DS-875)
      ++at;
      comment = false;
      quoted = false;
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

}  // namespace api
}  // namespace ds
}  // namespace drift
