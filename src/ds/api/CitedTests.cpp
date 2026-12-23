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

std::string CitedTests::after(const std::string& field, const std::vector<std::string>& tests) {
  std::vector<std::string> all = listed(field);
  for (const std::string& test : tests)
    if (std::find(all.begin(), all.end(), test) == all.end()) all.push_back(test);
  std::string out;
  for (const std::string& test : all) out += (out.empty() ? "" : "\n") + test;
  return out;
}

std::vector<std::string> CitedTests::listed(const std::string& field) {
  std::vector<std::string> out;
  std::string test;
  for (const char c : field + "\n") {
    if (c != ',' && c != '\n') {
      test += c;
      continue;
    }
    test.erase(0, test.find_first_not_of(" \t"));
    test.erase(test.find_last_not_of(" \t") + 1);
    if (!test.empty()) out.push_back(test);
    test.clear();
  }
  return out;
}

}  // namespace api
}  // namespace ds
}  // namespace drift
