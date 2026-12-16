#ifndef DRIFTSPEC_PARSE_RETIRED_HPP
#define DRIFTSPEC_PARSE_RETIRED_HPP

#include <string>
#include <vector>

namespace drift {
namespace ds {
namespace parse {

/// A construct the grammar once took and has since retired, and how a text written with it reads without it
/// (DS-1154, REQ-01696-1). The list is kept next to the grammar: a merge request that retires a construct from
/// grammar.js adds it here, so ds history still reads the versions written with it. Only ds history uses it; every
/// other command reads the grammar as it is.
class Retired {
 public:
  /// Every construct retired, oldest first: extern (DS-18).
  static const std::vector<Retired>& all();
  /// The construct as the grammar wrote it: "extern".
  const std::string& name() const noexcept { return name_; }
  /// The card that retired it: "DS-18".
  const std::string& card() const noexcept { return card_; }
  /// How a version read without it is marked: "without extern (DS-18)".
  std::string mark() const;
  /// The text with every use of the construct taken out, each line it held left empty so the rest stays on its
  /// line; the text itself when it holds none, or when a use is not closed.
  std::string takeOut(const std::string& text) const;

 private:
  using Cut = std::string (*)(const std::string&);
  Retired(std::string name, std::string card, Cut cut);
  /// Whether `line` opens an extern module: `extern`, then `module`, after any indentation.
  static bool opensExtern(const std::string& line);
  /// The braces `line` opens less those it closes, outside a `//` comment and a "string".
  static int depthOf(const std::string& line);
  /// extern module NAME { ... }, retired by DS-18: each block taken out whole, its lines left empty.
  static std::string cutExtern(const std::string& text);
  std::string name_;
  std::string card_;
  Cut cut_;
};

}  // namespace parse
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_PARSE_RETIRED_HPP
