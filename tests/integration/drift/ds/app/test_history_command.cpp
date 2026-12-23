// @verifies VER-01510-1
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

#include "Env.hpp"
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
  // outside git whatever the temporary directory lies in: git looks no higher than the folder's parent. CI's shuffled
  // runs give each its TMPDIR inside the checkout, a git work tree, where the folder was inside git (DS-1166)
  const drift::ds::test::Env ceiling("GIT_CEILING_DIRECTORIES", lone.parent_path().string().c_str());
  const Ran ran = run({"ds", "history", lone.string(), "-f", "json"});
  EXPECT_EQ(ran.code, 1);
  EXPECT_NE(ran.err.find("not inside a git work tree"), std::string::npos);
  std::error_code left;  // a folder of its own per run, removed after (DS-1156)
  std::filesystem::remove_all(lone, left);
}

/// The design with a till that may close and an enum of colours, for the line's steps.
std::string withColours(const std::string& colours, bool closes, const std::string& why = "it pays, it opens, it counts, it closes") {
  return "package shop {\n  module store {\n    requirement REQ-00001-1 {\n      title: the till\n      text: " + why +
         "\n    }\n    class Basket {\n      - lines: int\n      - owner: int\n      + total() -> int\n"
         "      + add(x: int) -> int\n    }\n    class Till {\n      + pay(x: int) -> int\n      + open() -> int\n" +
         std::string(closes ? "      + close() -> int\n" : "") + "    }\n    enum Colour {\n      " + colours + "\n    }\n  }\n}\n";
}

/// The lines -f line writes, each parsed: the index first, then one record per step.
std::vector<nlohmann::json> linesOf(const std::string& out) {
  std::vector<nlohmann::json> lines;
  size_t start = 0;
  while (start < out.size()) {
    size_t end = out.find('\n', start);
    if (end == std::string::npos) end = out.size();
    if (end > start) lines.push_back(nlohmann::json::parse(out.substr(start, end - start)));
    start = end + 1;
  }
  return lines;
}

/// The line's index has one entry per version after the first: the renamed class's step, with its counts and the
/// entities on each side, and the version that does not read as a gap that says why; then the step's own record
/// (DS-1153, REQ-01610-1).
// @verifies VER-01611-1
TEST_F(TestHistoryCommand, WritesTheLineIndexAndAStepPerVersion) {
  const Ran ran = run({"ds", "history", (root / "design").string(), "-f", "line"});
  ASSERT_EQ(ran.code, 0) << ran.err;
  const std::vector<nlohmann::json> lines = linesOf(ran.out);
  ASSERT_EQ(lines.size(), 2u) << ran.out;  // the index and one step
  const auto& entries = lines[0]["entries"];
  ASSERT_EQ(entries.size(), 2u) << lines[0];
  EXPECT_EQ(entries[0]["title"], "Cart is a basket");
  EXPECT_EQ(entries[0]["step"], 0);
  // the class and its four members, each a pair of the ladder the overlay marks renamed, as ds delta changes counts them
  EXPECT_EQ(entries[0]["counts"]["renamed"], 5) << entries[0];
  EXPECT_GT(entries[0]["entities"][0].get<int>(), 0);
  EXPECT_EQ(entries[1]["title"], "half a file");
  EXPECT_EQ(entries[1]["step"], -1);
  EXPECT_FALSE(entries[1]["why"].get<std::string>().empty());
  EXPECT_TRUE(lines[0].contains("lives"));
  EXPECT_EQ(lines[1]["title"], "Cart is a basket");
  EXPECT_EQ(lines[1]["counts"], entries[0]["counts"]);
  EXPECT_TRUE(lines[1].contains("overlay"));
}

/// A version written with extern, which DS-18 retired, is read without it: a step like any other, marked so in the
/// JSON's tick, in the line's entry and on stderr, while the version that does not read for another reason is still
/// left out (DS-1154, REQ-01696-1).
// @verifies VER-01696-1
TEST_F(TestHistoryCommand, AVersionWrittenWithARetiredConstructIsReadWithoutItAndMarked) {
  std::string old = design("Bag");  // a change of its own, so the version is a step and not the last again
  old.insert(old.find("  module store"), "  extern module std {        // names only\n    class string\n  }\n");
  commit(old, "the std catalogue");
  const Ran json = run({"ds", "history", (root / "design").string(), "-f", "json"});
  ASSERT_EQ(json.code, 0) << json.err;
  const auto doc = nlohmann::json::parse(json.out);
  ASSERT_EQ(doc["ticks"].size(), 3u) << json.out;
  EXPECT_EQ(doc["ticks"][2]["title"], "the std catalogue");
  EXPECT_EQ(doc["ticks"][2]["read"], "without extern (DS-18)");
  EXPECT_FALSE(doc["ticks"][1].contains("read"));
  EXPECT_NE(json.err.find("the std catalogue without extern (DS-18)"), std::string::npos) << json.err;
  EXPECT_NE(json.err.find("half a file: it does not read"), std::string::npos) << json.err;
  const Ran line = run({"ds", "history", (root / "design").string(), "-f", "line"});
  ASSERT_EQ(line.code, 0) << line.err;
  const std::vector<nlohmann::json> lines = linesOf(line.out);
  ASSERT_FALSE(lines.empty()) << line.out;
  const auto& entries = lines[0]["entries"];
  ASSERT_EQ(entries.size(), 3u) << line.out;
  EXPECT_EQ(entries[2]["title"], "the std catalogue");
  EXPECT_EQ(entries[2]["read"], "without extern (DS-18)");
  EXPECT_GE(entries[2]["step"].get<int>(), 0);
}

/// What only looks like a retired construct is not one: a requirement's prose holding a line that opens an extern
/// module reads as written, so its version is read as written, marked with nothing, its text whole (DS-1154,
/// REQ-01696-1). The construct is taken out before a version is read (DS-1248); the version as written decides.
// @verifies VER-01696-1
TEST_F(TestHistoryCommand, ProseThatOnlyLooksLikeARetiredConstructIsReadAsWritten) {
  std::string prose = design("Bag");  // a change of its own, so the version is a step
  prose.insert(prose.find("    class Till"),
               "    requirement REQ-00001-1 {\n      title: the till\n      text:\n        the catalogue was once written as\n"
               "        extern module std {\n        }\n        and is now text\n    }\n");
  commit(prose, "the catalogue as prose");
  const Ran json = run({"ds", "history", (root / "design").string(), "-f", "json"});
  ASSERT_EQ(json.code, 0) << json.err;
  const auto doc = nlohmann::json::parse(json.out);
  ASSERT_EQ(doc["ticks"].size(), 3u) << json.out;
  EXPECT_EQ(doc["ticks"][2]["title"], "the catalogue as prose");
  EXPECT_FALSE(doc["ticks"][2].contains("read")) << doc["ticks"][2];
  EXPECT_EQ(json.err.find("without extern"), std::string::npos) << json.err;
  const Ran line = run({"ds", "history", (root / "design").string(), "-f", "line"});
  ASSERT_EQ(line.code, 0) << line.err;
  const std::vector<nlohmann::json> lines = linesOf(line.out);
  ASSERT_GE(lines.size(), 2u) << line.out;
  EXPECT_FALSE(lines[0]["entries"].back().contains("read")) << lines[0]["entries"].back();
  bool added = false;  // the requirement is in the step: the version was read
  for (const auto& item : lines.back()["items"]) added = added || (item["key"] == "REQ-00001-1" && item["change"] == "added");
  EXPECT_TRUE(added) << lines.back()["items"];
}

/// A step lists each element it changed with its kind of change, a changed enum's values as the items they gained,
/// and draws the boxes it touched on the side after, the till with its new row marked added (DS-1153, REQ-01610-1).
// @verifies VER-01611-1
TEST_F(TestHistoryCommand, AStepSaysEachChangeWithItsFieldsAndDrawsTheBoxesItTouched) {
  commit(withColours("Red, Green, Blue, Black", false), "colours");
  commit(withColours("Red, Green, Blue, Black, White", true, "it pays, it opens, it counts, it closes, at night"),
         "white, and a till that closes");
  const Ran ran = run({"ds", "history", (root / "design").string(), "-f", "line"});
  ASSERT_EQ(ran.code, 0) << ran.err;
  const std::vector<nlohmann::json> lines = linesOf(ran.out);
  ASSERT_GE(lines.size(), 2u) << ran.out;
  const nlohmann::json& step = lines.back();
  ASSERT_EQ(step["title"], "white, and a till that closes");
  bool closes = false, white = false, prose = false;
  for (const auto& item : step["items"]) {
    if (item["key"] == "shop@store::Till::close" && item["change"] == "added") closes = true;
    if (item["key"] == "shop@store::Colour" && item["change"] == "changed")
      for (const auto& field : item["fields"])
        if (field.is_object() && field["plus"] == nlohmann::json::parse(R"(["White"])") && field["of"] == 5) white = true;
    // prose with commas in it is prose: its text before and after, not a list of what it gained (DS-1153)
    if (item["key"] == "REQ-00001-1" && item["change"] == "changed")
      prose = item["fields"]["text"] ==
              nlohmann::json::parse(R"(["it pays, it opens, it counts, it closes", "it pays, it opens, it counts, it closes, at night"])");
  }
  EXPECT_TRUE(closes) << step["items"];
  EXPECT_TRUE(prose) << step["items"];
  EXPECT_TRUE(white) << step["items"];
  const auto& after = step["drawn"]["after"];
  ASSERT_TRUE(after["marks"].contains("shop@store::Till")) << after["marks"];
  EXPECT_EQ(after["marks"]["shop@store::Till"]["rows"]["close"], "a");
  ASSERT_TRUE(after["svg"].is_string());
  EXPECT_NE(after["svg"].get<std::string>().find("data-id=\"shop@store::Till\""), std::string::npos);
  const auto& before = step["drawn"]["before"]["marks"];  // what was added has no side before; the enum changed has both
  EXPECT_FALSE(before.contains("shop@store::Till")) << before;
  ASSERT_TRUE(before.contains("shop@store::Colour")) << before;
  EXPECT_EQ(before["shop@store::Colour"]["box"], "c");
}

/// A merge request's merge commit, as GitLab writes it, names the merge request: its number and its own title stand
/// beside the merge's subject in the line's index (DS-1153, REQ-01610-1).
// @verifies VER-01611-1
TEST_F(TestHistoryCommand, AMergeCommitNamesItsMergeRequest) {
  std::ofstream(root / "design" / "shop.ds", std::ios::binary | std::ios::trunc) << withColours("Red, Green, Blue, Black", true);
  git("add -A");
  git("commit -q -m \"Merge branch 'dev/till' into 'main'\" -m \"The till closes\" -m \"See merge request deriva/drift/driftspec!42\"");
  const Ran ran = run({"ds", "history", (root / "design").string(), "-f", "line"});
  ASSERT_EQ(ran.code, 0) << ran.err;
  const std::vector<nlohmann::json> lines = linesOf(ran.out);  // kept: the entries are read from it
  ASSERT_FALSE(lines.empty()) << ran.out;
  const auto& entries = lines[0]["entries"];
  const auto& merged = entries[entries.size() - 1];
  EXPECT_EQ(merged["title"], "Merge branch 'dev/till' into 'main'");
  EXPECT_EQ(merged["mr"], 42);
  EXPECT_EQ(merged["about"], "The till closes");
  EXPECT_EQ(entries[0]["mr"], 0);  // a commit that is no merge names none
}

}  // namespace
