#include "drift/ds/api/SyntaxHint.hpp"

#include <algorithm>
#include <regex>

namespace drift {
namespace ds {
namespace api {

std::string SyntaxHint::rawLineOf(const std::string& text, int line) {
  std::size_t start = 0;
  for (int n = 1; n < line; ++n) {
    start = text.find('\n', start);
    if (start == std::string::npos) return "";
    ++start;
  }
  std::string out = text.substr(start, text.find('\n', start) - start);
  if (!out.empty() && out.back() == '\r') out.pop_back();
  return out;
}

std::string SyntaxHint::lineOf(const std::string& text, int line) {
  std::string out = rawLineOf(text, line);
  out.erase(0, out.find_first_not_of(" \t"));
  while (!out.empty() && (out.back() == '\r' || out.back() == ' ')) out.pop_back();
  return out;
}

bool SyntaxHint::startsWith(const std::string& text, const std::string& start) { return text.compare(0, start.size(), start) == 0; }

std::string SyntaxHint::forLine(const std::string& written, const std::string& where) {
  static const std::regex call(R"(^([A-Za-z_]\w*\s*=\s*)?[A-Za-z_][\w.]*\()");  // ok = stock.has(, self.stock.has(
  static const std::regex dotted(R"([A-Za-z_]\w*\.[A-Za-z_])");                 // shop.store
  const bool ruled =
      startsWith(written, "for ") || startsWith(written, "holds ") || startsWith(written, "never ") || startsWith(written, "where ");
  if (startsWith(written, "import ")) return "; there is no import: write a name of another package whole, as shop@store::Cart";
  // only a line that opens a block is shown a whole file: a stray } or a lone word is not (review of !563)
  if (where.find("at the top of the file") != std::string::npos && !startsWith(written, "package ") && !startsWith(written, "diagram ") &&
      !startsWith(written, "}") && written.find('{') != std::string::npos)
    return "; a file holds packages and diagrams: package shop { module store { class Cart { } } }";
  if (written.find("-->") != std::string::npos || startsWith(written, "[*]"))
    return "; a state machine writes initial Open, Open -> Paid on pay, and final Paid";
  if (startsWith(written, "if ") || startsWith(written, "} else") || startsWith(written, "else"))
    return "; a choice in a sequence is written alt <condition> { ... } else { ... }";
  if (std::regex_search(written, call)) return "; a call is written self -> stock.has(item) -> ok";
  if (ruled && startsWith(written, "for all ")) return "; a rule's range is written for class c in shop@store";
  if (written.find("==") != std::string::npos) return "; compare with one =";
  if (ruled && written.find(" and ") != std::string::npos)
    return "; the conditions of a rule are joined with commas: never m in c, m uses x";
  if (ruled && std::regex_search(written, dotted)) return "; a package and what it holds are joined with @ and ::, as shop@store::Cart";
  return "";
}

std::optional<Inside> SyntaxHint::insideTheBlock(const std::string& text, int line, int column, const model::Metamodel& metamodel) {
  const std::string raw = rawLineOf(text, line);
  const std::size_t brace = raw.find_last_not_of(" \t");
  if (brace == std::string::npos || raw[brace] != '{' || static_cast<int>(brace) + 1 != column) return std::nullopt;
  // the block's word: after a visibility mark, as - module stock {
  std::string written = lineOf(text, line);
  while (!written.empty() && (written[0] == '+' || written[0] == '-' || written[0] == '#' || written[0] == ' ')) written.erase(0, 1);
  const std::string word = written.substr(0, written.find_first_of(" \t{"));
  if (word.empty() || !metamodel.specNamed(word)) return std::nullopt;
  const int last = static_cast<int>(std::count(text.begin(), text.end(), '\n')) + 1;
  for (int next = line + 1; next <= last; ++next) {  // the first line inside that holds something
    const std::string inner = rawLineOf(text, next);
    const std::size_t at = inner.find_first_not_of(" \t");
    if (at == std::string::npos) continue;
    if (inner[at] == '}') return std::nullopt;  // an empty block: the mistake is not inside it
    const bool vowel = std::string("aeio").find(word[0]) != std::string::npos;
    return Inside{next, static_cast<int>(at) + 1, inner.substr(at), std::string(vowel ? "in an " : "in a ") + word};
  }
  return std::nullopt;
}

std::string SyntaxHint::of(const std::string& text, int line, const std::string& where) {
  const std::string written = lineOf(text, line);
  std::string hint = forLine(written, where);
  // a block that opens on the line, then a line it cannot take: the parser stops at the block's brace (M39)
  if (hint.empty() && !written.empty() && written.back() == '{') {
    const std::string next = lineOf(text, line + 1);
    if (!next.empty() && (hint = forLine(next, "")).size() > 0) hint = "; on line " + std::to_string(line + 1) + hint.substr(1);
  }
  return hint;
}

}  // namespace api
}  // namespace ds
}  // namespace drift
