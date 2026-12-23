// @verifies VER-01770-1
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <random>
#include <string>
#include <system_error>
#include <vector>

#include "drift/core/format/Format.hpp"
#include "drift/ds/api/CitedTests.hpp"
#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/app/CommandLine.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

using nlohmann::json;

/// --tests (REQ-01770-1): the tests that cite each verification, from a file whoever reads them writes, shown by ds
/// render and ds export on a small design of its own.
class TestCitedTests : public ::testing::Test {
 protected:
  std::filesystem::path root;

  void SetUp() override {
    root = std::filesystem::path(::testing::TempDir()) /
           (std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()) + "-" + std::to_string(std::random_device{}()));
    std::filesystem::create_directories(root);
  }
  void TearDown() override {
    std::error_code left;
    std::filesystem::remove_all(root, left);
  }

  /// A kettle whose first verification lists `boils` and whose second lists `stops`, "" for none.
  static std::string kettle(const std::string& boils, const std::string& stops) {
    const auto list = [](const std::string& tests) { return tests.empty() ? "" : "      tests:\n" + tests; };
    return "package kitchen {\n"
           "  requirement REQ-00001-1 {\n"
           "    title: The kettle shall boil the water\n"
           "    verification VER-00001-1 {\n"
           "      title: Unit tests boil the water\n"
           "      method: test\n" +
           list(boils) +
           "    }\n"
           "    verification VER-00002-1 {\n"
           "      title: Unit tests find the kettle stopped\n"
           "      method: test\n" +
           list(stops) +
           "    }\n"
           "  }\n"
           "  class Kettle {\n"
           "    @requirement REQ-00001-1\n"
           "  }\n"
           "}\n";
  }

  std::string written(const std::string& name, const std::string& text) const {
    const auto path = root / name;
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path) << text;
    return path.string();
  }

  /// A workspace folder with that design; every one has the same name, so what is drawn of two can be compared.
  std::string design(const std::string& where, const std::string& text) const {
    written(where + "/kitchen/kitchen.ds", text);
    return (root / where / "kitchen").string();
  }

  struct Ran {
    int code;
    std::string out;
    std::string err;
  };

  static Ran run(const std::vector<std::string>& words) {
    ::testing::internal::CaptureStdout();
    ::testing::internal::CaptureStderr();
    const int code = drift::ds::app::CommandLine().run(words);
    const std::string out = ::testing::internal::GetCapturedStdout();
    return {code, out, ::testing::internal::GetCapturedStderr()};
  }

  /// The tests an exported model gives a verification, as it writes them; "" when it gives none.
  static std::string testsOf(const std::string& model, const std::string& verification) {
    const json read = json::parse(model);
    for (const auto& e : read["entities"])
      if (e["id"] == verification) return e["fields"].value("tests", "");
    return "not in the model";
  }

  const std::string cited =
      R"({"verifications": {"VER-00001-1": ["tests/test_kettle.py::test_boils", "tests/test_kettle.py::test_boils_twice"],
          "VER-00002-1": ["tests/test_kettle.cpp::TestKettle.Stops"], "VER-00099-1": ["tests/test_pan.py::test_fries"]}})";
};

TEST_F(TestCitedTests, TheExportGivesEachVerificationTheTestsThatCiteItAfterTheOnesItLists) {
  const std::string dir = design("a", kettle("        tests/test_old.py::test_warms\n        tests/test_kettle.py::test_boils\n", ""));
  const Ran ran = run({"ds", "export", dir, "--tests", written("tests.json", cited)});
  ASSERT_EQ(ran.code, 0) << ran.err;
  EXPECT_EQ(testsOf(ran.out, "VER-00001-1"),
            "tests/test_old.py::test_warms\ntests/test_kettle.py::test_boils\ntests/test_kettle.py::test_boils_twice");
  EXPECT_EQ(testsOf(ran.out, "VER-00002-1"), "tests/test_kettle.cpp::TestKettle.Stops");
  EXPECT_EQ(ran.out.find("VER-00099-1"), std::string::npos);  // the design declares no such verification
  EXPECT_EQ(ran.out.find("test_fries"), std::string::npos);
}

TEST_F(TestCitedTests, TheSceneAndThePageAreTheOnesOfTheDesignThatListsThem) {
  const std::string listed =
      design("listed", kettle("        tests/test_kettle.py::test_boils\n        tests/test_kettle.py::test_boils_twice\n",
                              "        tests/test_kettle.cpp::TestKettle.Stops\n"));
  const std::string bare = design("bare", kettle("", ""));
  const std::string tests = written("tests.json", cited);
  // each verification as the scene carries it
  const auto traced = [](const Ran& ran) {
    const json scene = json::parse(ran.out);
    return scene.at("verifications");
  };
  const Ran was = run({"ds", "render", listed, "-f", "json"});
  const Ran is = run({"ds", "render", bare, "-f", "json", "--tests", tests});
  ASSERT_EQ(was.code, 0) << was.err;
  ASSERT_EQ(is.code, 0) << is.err;
  ASSERT_EQ(traced(was).size(), 2U);
  EXPECT_NE(traced(was).dump().find("test_boils_twice"), std::string::npos);
  EXPECT_EQ(traced(is), traced(was));
  const Ran page = run({"ds", "render", bare, "--tests", tests});
  ASSERT_EQ(page.code, 0) << page.err;
  const std::string mark = "const PACKED='";
  const auto at = page.out.find(mark) + mark.size();
  const std::string drawn = drift::core::format::common::Packing::unpack(page.out.substr(at, page.out.find('\'', at) - at));
  EXPECT_NE(drawn.find("tests/test_kettle.py::test_boils_twice"), std::string::npos);
}

TEST_F(TestCitedTests, WithoutTheFileAVerificationThatListsNoneShowsNone) {
  const std::string dir = design("a", kettle("", "        tests/test_kettle.cpp::TestKettle.Stops\n"));
  const Ran ran = run({"ds", "export", dir});
  ASSERT_EQ(ran.code, 0) << ran.err;
  EXPECT_EQ(testsOf(ran.out, "VER-00001-1"), "");
  EXPECT_EQ(testsOf(ran.out, "VER-00002-1"), "tests/test_kettle.cpp::TestKettle.Stops");
  // a file that speaks of neither changes nothing
  EXPECT_EQ(run({"ds", "export", dir, "--tests", written("none.json", R"({"verifications": {}})")}).out, ran.out);
}

TEST_F(TestCitedTests, AFileThatIsMissingOrOfAnotherShapeIsBadUsageThatSaysWhy) {
  const std::string dir = design("a", kettle("", ""));
  const auto refused = [&](const std::string& path, const std::string& why) {
    for (const char* verb : {"export", "render"}) {
      const Ran ran = run({"ds", verb, dir, "--tests", path});
      EXPECT_EQ(ran.code, 2) << verb << " " << path;
      EXPECT_TRUE(ran.out.empty()) << verb << " " << path;
      EXPECT_NE(ran.err.find(path), std::string::npos) << ran.err;
      EXPECT_NE(ran.err.find(why), std::string::npos) << ran.err;
    }
  };
  refused((root / "nowhere.json").string(), "cannot read the tests from");
  refused(root.string(), "cannot read the tests from");
  refused(written("text.json", "VER-00001-1: test_boils"), "it is not JSON");
  refused(written("list.json", "[]"), "no \"verifications\" object");
  refused(written("other.json", R"({"tests": {}})"), "no \"verifications\" object");
  refused(written("one.json", R"({"verifications": {"VER-00001-1": "test_boils"}})"), "the tests of VER-00001-1 are not a list of texts");
  refused(written("number.json", R"({"verifications": {"VER-00001-1": [1]}})"), "the tests of VER-00001-1 are not a list of texts");
}

TEST_F(TestCitedTests, AWorkspaceKeepsTheCitedTestsWhenItReloads) {
  const drift::ds::model::Metamodel metamodel;
  auto workspace = drift::ds::api::Workspace::madeFor(metamodel, {{"k.ds", kettle("", "")}}, drift::ds::api::Output::Model);
  workspace.cite(drift::ds::api::CitedTests::of(cited));
  EXPECT_EQ(testsOf(workspace.exportModel(), "VER-00002-1"), "tests/test_kettle.cpp::TestKettle.Stops");
  workspace.reload({{"k.ds", kettle("", "        tests/test_old.py::test_cools\n")}}, true);
  EXPECT_EQ(testsOf(workspace.exportModel(), "VER-00002-1"), "tests/test_old.py::test_cools\ntests/test_kettle.cpp::TestKettle.Stops");
}

}  // namespace
