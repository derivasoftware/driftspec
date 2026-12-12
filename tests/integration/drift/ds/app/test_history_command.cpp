#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <random>
#include <string>
#include <system_error>
#include <vector>

#include "drift/ds/app/CommandLine.hpp"

namespace {

/// ds history over a git repository made here (REQ-01510-1): three commits of one workspace, the class Cart renamed
/// Basket in the second with its members as they were, and a third that does not read.
class TestHistoryCommand : public ::testing::Test {
 protected:
  std::filesystem::path root;

  static std::string design(const std::string& cart) {
    return "package shop {\n  module store {\n    class " + cart +
           " {\n      - lines: int\n      - owner: int\n      + total() -> int\n      + add(x: int) -> int\n    }\n"
           "    class Till {\n      + pay(x: int) -> int\n      + open() -> int\n    }\n  }\n}\n";
  }

  /// A git command in the repository, with an author of its own so no user's configuration is read.
  void git(const std::string& words) const {
    const std::string command = "git -C \"" + root.string() + "\" -c user.name=ds -c user.email=ds@example.invalid " + words;
    ASSERT_EQ(std::system(command.c_str()), 0) << command;
  }

  void commit(const std::string& text, const std::string& subject) {
    std::ofstream(root / "design" / "shop.ds", std::ios::binary | std::ios::trunc) << text;
    git("add -A");
    git("commit -q -m \"" + subject + "\"");
  }

  void SetUp() override {
    root = std::filesystem::path(::testing::TempDir()) /
           (std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()) + "-" + std::to_string(std::random_device{}()));
    std::filesystem::create_directories(root / "design");
    git("init -q");
    commit(design("Cart"), "the shop");
    commit(design("Basket"), "Cart is a basket");
    commit("package shop {\n", "half a file");
  }
  // removed whatever a test left unreadable; a folder of its own per run, so none is shared (DS-1156)
  void TearDown() override {
    std::error_code left;
    std::filesystem::remove_all(root, left);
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
};

/// Two versions read, the third left out; one tick each with its subject; the class renamed is one box, under its new
/// key, alive at both steps, the second step matched it, and the box says the key it was before.
TEST_F(TestHistoryCommand, ReadsAGitLineAsStepsWithTicksAndOneRenamedBox) {
  const Ran ran = run({"ds", "history", (root / "design").string(), "-f", "json"});
  ASSERT_EQ(ran.code, 0) << ran.err;
  const auto doc = nlohmann::json::parse(ran.out);
  ASSERT_EQ(doc["ticks"].size(), 2u);
  EXPECT_NE(ran.err.find("left out"), std::string::npos) << ran.err;  // the version that does not read is named
  EXPECT_NE(ran.err.find("half a file: it does not read"), std::string::npos) << ran.err;
  EXPECT_EQ(doc["ticks"][0]["title"], "the shop");
  EXPECT_EQ(doc["ticks"][1]["title"], "Cart is a basket");
  EXPECT_EQ(doc["ticks"][1]["author"], "ds");
  EXPECT_EQ(doc["ticks"][1]["counts"]["matched"], 1);
  std::vector<std::string> classes;
  for (const auto& box : doc["lives"]["boxes"])
    if (box["kind"] == "class") {
      classes.push_back(box["key"].get<std::string>());
      EXPECT_EQ(box["life"], nlohmann::json::parse("[[0,2]]")) << box["key"];
      if (box["key"] == "shop@store::Basket")  // renamed at step 1: it says what it was and when (driftcore's was)
        EXPECT_EQ(box["was"], nlohmann::json::parse(R"([[1,"shop@store::Cart"]])")) << box;
      else
        EXPECT_FALSE(box.contains("was")) << box;  // a box never renamed writes none
    }
  EXPECT_EQ(classes, (std::vector<std::string>{"shop@store::Basket", "shop@store::Till"}));
}

/// The page is the last version's viewer carrying the boxes' lives, so it has the global map and the replay.
TEST_F(TestHistoryCommand, WritesTheLastVersionsPageWithTheLives) {
  const std::string page = (root / "history.html").string();
  const Ran ran = run({"ds", "history", (root / "design").string(), "-o", page});
  ASSERT_EQ(ran.code, 0) << ran.err;
  std::ifstream in(page, std::ios::binary);
  const std::string html((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  EXPECT_NE(html.find("const LIVES='"), std::string::npos);
  EXPECT_NE(html.find("<title>design · history"), std::string::npos);
}

/// What git holds is read, not what it would export: a .gitattributes that keeps .ds files out of an archive hides
/// nothing, and a file whose name is longer than a tar header holds is read whole.
TEST_F(TestHistoryCommand, ReadsWhatGitHoldsNotWhatItWouldExport) {
  std::ofstream(root / ".gitattributes", std::ios::binary) << "*.ds export-ignore\n";
  std::ofstream(root / "design" / (std::string(120, 'w') + ".ds"), std::ios::binary)
      << "package far {\n  module away {\n    class Long {\n      + go() -> int\n    }\n  }\n}\n";
  commit(design("Basket"), "a long name");  // shop.ds whole again, so the version reads
  const Ran ran = run({"ds", "history", (root / "design").string(), "-f", "json"});
  ASSERT_EQ(ran.code, 0) << ran.err;
  const auto doc = nlohmann::json::parse(ran.out);
  bool found = false, basket = false;
  for (const auto& box : doc["lives"]["boxes"]) {
    found = found || box["key"] == "far@away::Long";
    basket = basket || box["key"] == "shop@store::Basket";
  }
  EXPECT_TRUE(found) << ran.out;
  EXPECT_TRUE(basket) << ran.out;
}

/// A workspace outside any git work tree has no history to read: no-history, exit 1.
TEST_F(TestHistoryCommand, AFolderOutsideGitHasNoHistory) {
  const auto lone = std::filesystem::path(::testing::TempDir()) / ("ds-history-outside-" + std::to_string(std::random_device{}()));
  std::filesystem::create_directories(lone);
  std::ofstream(lone / "a.ds") << design("Cart");
  const Ran ran = run({"ds", "history", lone.string(), "-f", "json"});
  EXPECT_EQ(ran.code, 1);
  EXPECT_NE(ran.err.find("not inside a git work tree"), std::string::npos);
  std::error_code left;  // a folder of its own per run, removed after (DS-1156)
  std::filesystem::remove_all(lone, left);
}

}  // namespace
