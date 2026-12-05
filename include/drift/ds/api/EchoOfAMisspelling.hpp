#ifndef DRIFT_DS_API_ECHOOFAMISSPELLING_HPP
#define DRIFT_DS_API_ECHOOFAMISSPELLING_HPP

#include <optional>
#include <set>
#include <string>
#include <utility>

#include "drift/core/parse/Parser.hpp"

namespace drift {
namespace ds {
namespace api {

/// Which syntax errors only echo a misspelt opener (DS-875, NEW-25), such as `clas Shelf {`: the parser never saw its
/// block, so until the block around it closes it reads lines in the wrong place. Read from the opener's own error, as
/// the parser words it (the quoted text, the place, "; it takes ..."), and from the file's text.
class EchoOfAMisspelling {
 public:
  /// The echo of `opener`, an error at its line of `text`, when it is a misspelt opener; none for any other error.
  static std::optional<EchoOfAMisspelling> of(const drift::core::parse::FileError& opener, const std::string& text);
  /// Whether `e`, an error after the opener, only echoes it.
  bool echoes(const drift::core::parse::FileError& e) const;

 private:
  EchoOfAMisspelling(int blockEnd, int aroundEnd, std::string place, std::set<std::string> takes);
  static std::string placeIn(const std::string& detail);                    ///< the place an error names, "in a module"
  static std::set<std::string> takenIn(const std::string& detail);          ///< what that place takes, as the error lists it
  static std::string firstWord(const std::string& detail);                  ///< the first word of what it found unexpected
  static std::string misspeltWord(const std::string& detail);               ///< the word of a misspelt opener, or empty
  static std::pair<int, int> blockEnds(const std::string& text, int line);  ///< where a block closes, and the one around it

  int blockEnd_;
  int aroundEnd_;
  std::string place_;
  std::set<std::string> takes_;
};

}  // namespace api
}  // namespace ds
}  // namespace drift

#endif  // DRIFT_DS_API_ECHOOFAMISSPELLING_HPP
