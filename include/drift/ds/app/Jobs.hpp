#ifndef DRIFTSPEC_APP_JOBS_HPP
#define DRIFTSPEC_APP_JOBS_HPP

#include <string>

#include "CLI/CLI.hpp"

namespace drift {
namespace ds {
namespace app {

/// How many files a command parses at once, as -j and --jobs take it (DS-859): a whole number, 1 or more.
class Jobs {
 public:
  /// The check of the option: "" for a whole number of 1 or more, else what it takes, in words.
  static std::string why(const std::string& written);
  /// That check, as the options -j and --jobs take it.
  static CLI::Validator validator();
};

}  // namespace app
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_APP_JOBS_HPP
