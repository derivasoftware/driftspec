#include <gtest/gtest.h>

#include <filesystem>
#include <random>
#include <stdexcept>
#include <string>
#include <system_error>

#include "Env.hpp"
#include "drift/ds/app/GitVersions.hpp"

namespace {

/// A workspace's versions as git holds them (DS-1082): a folder outside a git work tree says why, and a revision is
/// refused before git is asked when it is written with what a revision never holds.
TEST(TestGitVersions, AFolderOutsideGitSaysWhyAndReadsNothing) {
  const auto lone = std::filesystem::path(::testing::TempDir()) / ("ds-git-versions-outside-" + std::to_string(std::random_device{}()));
  std::filesystem::create_directories(lone);
  // outside git whatever the temporary directory lies in: git looks no higher than the folder's parent. CI's shuffled
  // runs give each its TMPDIR inside the checkout, a git work tree, where the folder was inside git (DS-1166)
  const drift::ds::test::Env ceiling("GIT_CEILING_DIRECTORIES", lone.parent_path().string().c_str());
  const drift::ds::app::GitVersions git(lone.string());
  EXPECT_NE(git.why().find("not inside a git work tree"), std::string::npos);
  EXPECT_THROW(git.line("", ""), std::invalid_argument);
  EXPECT_THROW(git.filesAt("HEAD"), std::invalid_argument);
  std::error_code left;  // a folder of its own per run, removed after (DS-1156)
  std::filesystem::remove_all(lone, left);
}

TEST(TestGitVersions, ARevisionWithOtherThanItsLettersIsRefused) {
  const drift::ds::app::GitVersions git(DRIFTSPEC_EXAMPLES_DIR);
  if (!git.why().empty()) GTEST_SKIP() << git.why();  // a source tree that is no git work tree
  EXPECT_THROW(git.filesAt("HEAD; rm -rf x"), std::invalid_argument);
  EXPECT_THROW(git.filesAt("--output=x"), std::invalid_argument);
  EXPECT_THROW(git.line("", "a b"), std::invalid_argument);
}

}  // namespace
