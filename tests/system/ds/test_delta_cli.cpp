// ds delta match (REQ-01478-1) and changes (REQ-01540-1), run as a user runs it: two folders, two versions of one design, the
// correspondence as JSON, the same at one and eight jobs; a path without a workspace is no-workspace.
// @verifies SVER-01544-1
#include <gtest/gtest.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>

namespace {

/// What ds writes on stdout, and how it ended: through the system's own shell, sh or cmd (DS-915).
std::string ds(const std::string& args) {
  std::string out;
#ifdef _WIN32
  const std::string command = std::string(DRIFTSPEC_DS_BIN) + " " + args + " 2>NUL";
  if (FILE* p = ::_popen(command.c_str(), "rb")) {
    char buffer[4096];
    size_t n;
    while ((n = fread(buffer, 1, sizeof buffer, p)) > 0) out.append(buffer, n);
    out += "exit " + std::to_string(::_pclose(p)) + "\n";
  }
#else
  const std::string command = std::string(DRIFTSPEC_DS_BIN) + " " + args + " 2>/dev/null; echo \"exit $?\"";
  if (FILE* p = ::popen(command.c_str(), "r")) {
    char buffer[4096];
    size_t n;
    while ((n = fread(buffer, 1, sizeof buffer, p)) > 0) out.append(buffer, n);
    ::pclose(p);
  }
#endif
  return out;
}

/// Two folders in a temporary folder of the test's own: shop with Cart, then shop with Cart renamed Basket.
class TestDeltaCli : public ::testing::Test {
 protected:
  std::filesystem::path root;

  void write(const std::string& version, const std::string& cart) {
    std::filesystem::create_directories(root / version);
    std::ofstream(root / version / "shop.ds") << "package shop {\n  module store {\n    class " << cart
                                              << " {\n      - lines: int\n      - owner: int\n      + total() -> int\n    }\n  }\n}\n";
  }

  void SetUp() override {
    // a folder of its own per run: no other job on the runner, nor one another user left, shares it (DS-1156)
    root = std::filesystem::temp_directory_path() /
           ("ds-delta-cli-" + std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()) + "-" +
            std::to_string(std::random_device{}()));
    write("before", "Cart");
    write("after", "Basket");
  }
  void TearDown() override { std::filesystem::remove_all(root); }
};

// @verifies SVER-01478-1
TEST_F(TestDeltaCli, MatchesTwoVersionsAndSaysWhatFoundEachPair) {
  const std::string args = "delta match " + (root / "before").string() + " " + (root / "after").string();
  const std::string one = ds(args);
  EXPECT_NE(one.find("\"before\": \"shop@store::Cart\""), std::string::npos) << one;
  EXPECT_NE(one.find("\"after\": \"shop@store::Basket\""), std::string::npos) << one;
  EXPECT_NE(one.find("\"rule\": \"neighbours\""), std::string::npos) << one;
  EXPECT_NE(one.find("exit 0"), std::string::npos) << one;
  EXPECT_EQ(ds(args + " -j8"), one);
}

TEST_F(TestDeltaCli, WritesWhatChangedBetweenTwoVersions) {
  const std::string args = "delta changes " + (root / "before").string() + " " + (root / "after").string();
  const std::string one = ds(args);
  EXPECT_NE(one.find("\"mark\": \"renamed\""), std::string::npos) << one;
  EXPECT_NE(one.find("\"key\": \"shop@store::Basket\""), std::string::npos) << one;
  EXPECT_NE(one.find("\"findings\": []"), std::string::npos) << one;
  EXPECT_NE(one.find("exit 0"), std::string::npos) << one;
  EXPECT_EQ(ds(args + " -j8"), one);
}

// @verifies SVER-01478-1
// @verifies SVER-01544-1
TEST_F(TestDeltaCli, APathWithoutAWorkspaceIsNoWorkspace) {
  EXPECT_NE(ds("delta match " + (root / "nowhere").string() + " " + (root / "after").string()).find("exit 2"), std::string::npos);
  EXPECT_NE(ds("delta changes " + (root / "nowhere").string() + " " + (root / "after").string()).find("exit 2"), std::string::npos);
  EXPECT_NE(ds("delta compare " + (root / "before").string() + " " + (root / "after").string()).find("exit 2"), std::string::npos);
}

/// The same version read from two checkouts at different paths is one version: nothing moved, nothing at all changed
/// (DS-1155). Its folder is its own, named at random, so no other run of it shares or leaves it (DS-1156).
TEST(TestDeltaCliSameVersion, TheSameVersionUnderTwoPathsChangesNothing) {
  const std::filesystem::path root = std::filesystem::temp_directory_path() / ("ds-delta-same-" + std::to_string(std::random_device{}()));
  for (const char* folder : {"one/design", "two/copy/design"}) {
    std::filesystem::create_directories(root / folder);
    std::ofstream(root / folder / "shop.ds") << "package shop {\n  module store {\n    class Cart {\n      - lines: int\n"
                                                "      + total() -> int\n    }\n  }\n}\n";
  }
  const std::string out = ds("delta changes " + (root / "one/design").string() + " " + (root / "two/copy/design").string());
  std::filesystem::remove_all(root);
  EXPECT_NE(out.find("\"marks\": []"), std::string::npos) << out;
  EXPECT_EQ(out.find("\"mark\": \"moved\""), std::string::npos) << out;
  EXPECT_NE(out.find("exit 0"), std::string::npos) << out;
}

}  // namespace
