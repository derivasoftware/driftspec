// @verifies VER-01510-1
#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <system_error>
#include <vector>

#include "drift/ds/app/GitVersions.hpp"

namespace {

/// A line's versions read along it, in three git processes for the whole line (DS-1250, REQ-01510-1): each version is
/// handed exactly the files filesAt reads at it, through every kind of change git records.
class TestGitVersionsAlong : public ::testing::Test {
 protected:
  std::filesystem::path root;

  void git(const std::string& words) const {
    const std::string command = "git -C \"" + root.string() + "\" -c user.name=ds -c user.email=ds@example.invalid " + words;
    ASSERT_EQ(std::system(command.c_str()), 0) << command;
  }
  void write(const std::string& path, const std::string& text) const {
    std::filesystem::create_directories((root / path).parent_path());
    std::ofstream(root / path, std::ios::binary | std::ios::trunc) << text;
  }
  void commit(const std::string& subject) {
    git("add -A");
    git("commit -q -m \"" + subject + "\"");
  }
  static std::string shop(const std::string& name) { return "package shop {\n  module store {\n    class " + name + " {\n    }\n  }\n}\n"; }

  void SetUp() override {
    root = std::filesystem::path(::testing::TempDir()) /
           (std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()) + "-" + std::to_string(std::random_device{}()));
    std::filesystem::create_directories(root);
    git("init -q -b main");
    write("design/a.ds", shop("A"));
    write("design/notes.txt", "not a design file\n");
    write("other/outside.ds", shop("Outside"));
    commit("a, a note and a file outside the folder");
    write("design/a.ds", shop("A2"));
    write("design/sub/c.ds", shop("C"));
    commit("a changed, c added below");
    write("other/outside.ds", shop("Elsewhere"));
    commit("only outside the folder");
    std::filesystem::remove(root / "design" / "a.ds");
    write("design/notes.txt", "still not a design file\n");
    commit("a removed, the note changed");
    // a symbolic link named .ds is no file of the design: put in the index as git records one, on any system
    write("empty", "");
    git("hash-object -w empty");  // the empty blob, the link's target: e69de29b
    git("update-index --add --cacheinfo 120000,e69de29bb2d1d6434b8b29ae775ad8c2e48c5391,design/link.ds");
    git("commit -q -m \"a link\"");
    git("checkout -q -b side");
    write("design/d.ds", shop("D"));
    commit("d, on a side branch");
    write("design/d.ds", shop("D2"));
    commit("d changed on the side branch");
    git("checkout -q main");
    write("design/e.ds", shop("E"));
    commit("e, on the line");
    git("merge -q --no-ff -m \"the side branch merged\" side");
    std::filesystem::rename(root / "design" / "sub" / "c.ds", root / "design" / "sub" / "renamed.ds");
    commit("c renamed");
    write("design/x.ds", shop("X"));
    git("update-index --add --chmod=+x design/x.ds");
    commit("x, executable");
    write("design/x.ds", shop("X2"));
    commit("x changed");
  }
  void TearDown() override {
    std::error_code left;  // a folder of its own per run, removed after (DS-1156)
    std::filesystem::remove_all(root, left);
  }

  /// Each version along the line against filesAt at it: the same files, the same texts, in the line's order.
  static void sameAsFilesAt(const drift::ds::app::GitVersions& versions, const std::vector<drift::ds::app::Revision>& line) {
    std::vector<std::string> visited;
    versions.along(line, [&](const drift::ds::app::Revision& revision, const drift::ds::api::Files& files) {
      visited.push_back(revision.id);
      EXPECT_EQ(files, versions.filesAt(revision.id)) << revision.title;
    });
    std::vector<std::string> ids;
    for (const auto& revision : line) ids.push_back(revision.id);
    EXPECT_EQ(visited, ids);
  }
};

TEST_F(TestGitVersionsAlong, EachVersionAlongTheLineHoldsWhatFilesAtReadsAtIt) {
  const drift::ds::app::GitVersions versions((root / "design").string());
  ASSERT_EQ(versions.why(), "");
  const std::vector<drift::ds::app::Revision> line = versions.line("", "");
  ASSERT_GE(line.size(), 9u);  // every commit that touched the folder on the first-parent line, the side branch's merge one
  sameAsFilesAt(versions, line);
  drift::ds::api::Files last;
  versions.along(line, [&](const drift::ds::app::Revision&, const drift::ds::api::Files& files) { last = files; });
  std::vector<std::string> names;
  for (const auto& [path, text] : last) names.push_back(std::filesystem::path(path).filename().string());
  EXPECT_EQ(names, (std::vector<std::string>{"d.ds", "e.ds", "renamed.ds", "x.ds"}));  // no link, no note, nothing outside
}

TEST_F(TestGitVersionsAlong, ARangeStartsAtItsFirstVersionAndHoldsWhatFilesAtReads) {
  const drift::ds::app::GitVersions versions((root / "design").string());
  const std::vector<drift::ds::app::Revision> all = versions.line("", "");
  ASSERT_GE(all.size(), 4u);
  const std::vector<drift::ds::app::Revision> range = versions.line(all[2].id, all[all.size() - 2].id);
  ASSERT_EQ(range.front().id, all[2].id);
  sameAsFilesAt(versions, range);
  sameAsFilesAt(versions, {all.front()});  // one version: its tree, and nothing changed after it
  sameAsFilesAt(versions, {});
}

TEST_F(TestGitVersionsAlong, ARangeFromASideBranchHoldsWhatFilesAtReadsAtEachVersion) {
  // a first version off the last one's first-parent line: the main line's changes after the branch point are not
  // changes to it, so each version is read as filesAt reads it
  const drift::ds::app::GitVersions versions((root / "design").string());
  std::string side;
  std::ifstream(root / ".git" / "refs" / "heads" / "side") >> side;
  ASSERT_EQ(side.size(), 40u);
  const std::vector<drift::ds::app::Revision> range = versions.line(side, "");
  ASSERT_GE(range.size(), 3u);  // the side commit, then e on the line and what came after
  EXPECT_EQ(range.front().id, side);
  sameAsFilesAt(versions, range);
}

}  // namespace
