#include "drift/ds/parse/Retired.hpp"

#include <cctype>
#include <cstddef>
#include <utility>

namespace drift {
namespace ds {
namespace parse {

bool Retired::opensExtern(const std::string& line) {
  std::size_t i = 0;
  while (i < line.size() && std::isspace(static_cast<unsigned char>(line[i]))) ++i;
  if (line.compare(i, 6, "extern") != 0) return false;
  i += 6;
  if (i >= line.size() || !std::isspace(static_cast<unsigned char>(line[i]))) return false;
  while (i < line.size() && std::isspace(static_cast<unsigned char>(line[i]))) ++i;
  return line.compare(i, 6, "module") == 0;
}

int Retired::depthOf(const std::string& line) {
  int depth = 0;
  bool quoted = false;
  for (std::size_t i = 0; i < line.size(); ++i) {
    const char c = line[i];
    if (quoted) {
      if (c == '\\')
        ++i;
      else if (c == '"')
        quoted = false;
      continue;
    }
    if (c == '"')
      quoted = true;
    else if (c == '/' && i + 1 < line.size() && line[i + 1] == '/')
      break;
    else if (c == '{')
      ++depth;
    else if (c == '}')
      --depth;
  }
  return depth;
}

// the catalogue of names nobody designs, retired by DS-18 when such a name became text
std::string Retired::cutExtern(const std::string& text) {
  std::string out;
  out.reserve(text.size());
  bool inside = false;
  bool cut = false;
  int depth = 0;
  std::size_t start = 0;
  while (start < text.size()) {
    std::size_t end = text.find('\n', start);
    const bool last = end == std::string::npos;
    if (last) end = text.size();
    const std::string line = text.substr(start, end - start);
    if (!inside && opensExtern(line)) {
      depth = depthOf(line);
      inside = depth > 0;
      cut = true;
    } else if (inside) {
      depth += depthOf(line);
      inside = depth > 0;
    } else {
      out += line;
    }
    if (!last) out += '\n';
    start = end + 1;
  }
  if (inside || !cut) return text;  // a block left open is not this construct: the text as it was
  return out;
}

Retired::Retired(std::string name, std::string card, Cut cut) : name_(std::move(name)), card_(std::move(card)), cut_(cut) {}

const std::vector<Retired>& Retired::all() {
  static const std::vector<Retired> retired{Retired("extern", "DS-18", &cutExtern)};
  return retired;
}

std::string Retired::mark() const { return "without " + name_ + " (" + card_ + ")"; }

std::string Retired::takeOut(const std::string& text) const { return cut_(text); }

}  // namespace parse
}  // namespace ds
}  // namespace drift
