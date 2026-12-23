#include "drift/ds/api/CitedTests.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace drift {
namespace ds {
namespace api {

CitedTests CitedTests::of(const std::string& json) {
  const auto in = nlohmann::json::parse(json, nullptr, false);  // no exception: what is wrong is said here
  if (in.is_discarded()) throw std::invalid_argument("it is not JSON");
  if (!in.is_object() || !in.contains("verifications") || !in["verifications"].is_object())
    throw std::invalid_argument("it has no \"verifications\" object, the tests of each verification by its identifier");
  CitedTests out;
  for (const auto& [verification, tests] : in["verifications"].items()) {
    const bool texts = tests.is_array() && std::all_of(tests.begin(), tests.end(), [](const auto& t) { return t.is_string(); });
    if (!texts) throw std::invalid_argument("the tests of " + verification + " are not a list of texts");
    out.tests_[verification] = tests.template get<std::vector<std::string>>();
  }
  return out;
}

std::string CitedTests::shown(const std::vector<std::string>& tests) {
  std::vector<std::string> once;
  for (const std::string& test : tests)
    if (std::find(once.begin(), once.end(), test) == once.end()) once.push_back(test);
  std::string out;
  for (const std::string& test : once) out += (out.empty() ? "" : "\n") + test;
  return out;
}

}  // namespace api
}  // namespace ds
}  // namespace drift
