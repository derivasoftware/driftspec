#include <gtest/gtest.h>

#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "drift/ds/api/CitedTests.hpp"

namespace {

using drift::ds::api::CitedTests;

/// The tests that cite each verification, read from their document.
class TestCitedTests : public ::testing::Test {};

TEST_F(TestCitedTests, AreReadByVerification) {
  const auto cited = CitedTests::of(R"({"verifications": {"VER-00001-1": ["a.py::one", "a.py::two"], "VER-00002-1": []}, "more": 1})");
  EXPECT_EQ(cited.byVerification(),
            (std::map<std::string, std::vector<std::string>>{{"VER-00001-1", {"a.py::one", "a.py::two"}}, {"VER-00002-1", {}}}));
  EXPECT_TRUE(CitedTests{}.byVerification().empty());
}

TEST_F(TestCitedTests, AreShownEachOnceAndOneALine) {
  EXPECT_EQ(CitedTests::shown({"a.py::one", "a.py::two", "a.py::one"}), "a.py::one\na.py::two");
  EXPECT_EQ(CitedTests::shown({}), "");
}

TEST_F(TestCitedTests, OfAnotherShapeAreRefusedSayingWhatIsWrong) {
  for (const char* wrong : {"", "[]", "{}", R"({"verifications": []})", R"({"verifications": {"VER-00001-1": "a"}})",
                            R"({"verifications": {"VER-00001-1": [1]}})"})
    EXPECT_THROW(CitedTests::of(wrong), std::invalid_argument) << wrong;
}

}  // namespace
