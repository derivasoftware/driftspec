#ifndef DRIFTSPEC_API_CITEDTESTS_HPP
#define DRIFTSPEC_API_CITEDTESTS_HPP

#include <map>
#include <string>
#include <vector>

namespace drift {
namespace ds {
namespace api {

/// The tests that cite each verification, as whoever reads the tests writes them:
/// {"verifications": {"VER-00001-1": ["tests/test_cart.py::test_total", ...]}}. ds reads no test and runs no other tool:
/// it is handed this document, and shows its tests on the verifications of the design.
class CitedTests {
 public:
  CitedTests() = default;  ///< none: every verification keeps the tests it lists
  /// The document read; std::invalid_argument, saying what is wrong, when it is not one.
  static CitedTests of(const std::string& json);
  /// The tests by verification, its identifier with its revision.
  const std::map<std::string, std::vector<std::string>>& byVerification() const { return tests_; }
  /// The tests a verification lists, as its field holds them, and then these, each once and one a line.
  static std::string after(const std::string& field, const std::vector<std::string>& tests);

 private:
  static std::vector<std::string> listed(const std::string& field);  ///< the tests a field holds, by line or by comma
  std::map<std::string, std::vector<std::string>> tests_;            ///< by verification
};

}  // namespace api
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_API_CITEDTESTS_HPP
