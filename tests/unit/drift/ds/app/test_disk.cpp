#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <stdexcept>
#include <string>
#include <system_error>

#include "drift/ds/app/Disk.hpp"

namespace {

/// What the command line reads from the disk (DS-83, DS-409): a directory with a .ds file under it is a workspace,
/// read as the Api takes it; a file is read whole; a workspace's page is titled after its last name.
class Disks : public ::testing::Test {
 protected:
  const std::string hola = std::string(DRIFTSPEC_EXAMPLES_DIR) + "/hola";
  std::filesystem::path root;
  std::string empty;
  std::string file;

  void SetUp() override {
    root = std::filesystem::path(::testing::TempDir()) /
           (std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()) + "-" + std::to_string(std::random_device{}()));
    std::filesystem::create_directories(root / "empty" / "inner");
    empty = (root / "empty").string();
    file = (root / "note.txt").string();
    std::ofstream(file) << "not a design\n";
  }
  // removed whatever a test left unreadable; a folder of its own per run, so none is shared (DS-1156)
  void TearDown() override {
    std::error_code left;
    std::filesystem::remove_all(root, left);
  }
};

class TestDisk : public Disks {};

TEST_F(TestDisk, ADirectoryIsOneAndAFileOrNothingIsNot) {
  EXPECT_TRUE(drift::ds::app::Disk::isDirectory(hola));
  EXPECT_FALSE(drift::ds::app::Disk::isDirectory(file));
  EXPECT_FALSE(drift::ds::app::Disk::isDirectory(hola + "/no-such-thing"));
}

TEST_F(TestDisk, ADirectoryHoldsADesignWhenADsFileLiesUnderIt) {
  EXPECT_TRUE(drift::ds::app::Disk::holdsDesign(hola));
  EXPECT_FALSE(drift::ds::app::Disk::holdsDesign(empty));
}

TEST_F(TestDisk, WhyAPathIsNoWorkspaceIsSaidAndAWorkspaceHasNoWhy) {
  EXPECT_EQ(drift::ds::app::Disk::whyNoWorkspace(hola), "");
  EXPECT_EQ(drift::ds::app::Disk::whyNoWorkspace(file), "cannot read " + file + ": not a directory");
  EXPECT_EQ(drift::ds::app::Disk::whyNoWorkspace(empty), "no .ds file under " + empty + ": it is not a workspace");
  // a path nothing is at is said so, not called "not a directory" (DS-859, LANG-06)
  EXPECT_EQ(drift::ds::app::Disk::whyNoWorkspace(hola + "/no-such-thing"), "cannot read " + hola + "/no-such-thing: it does not exist");
}

TEST_F(TestDisk, APathUnderAFolderThatCannotBeOpenedIsNotSaidToBeMissing) {  // review of !568
  const auto closed = root / "closed";
  std::filesystem::create_directories(closed / "inside");
  std::filesystem::permissions(closed, std::filesystem::perms::none);
  std::error_code probe;
  std::filesystem::exists(closed / "inside", probe);
  if (probe) {  // as root, or on a system with no such permission, every folder opens: then nothing to try
    EXPECT_EQ(drift::ds::app::Disk::whyNoWorkspace((closed / "inside").string()),
              "cannot read " + (closed / "inside").string() + ": it cannot be opened");
  }
  std::filesystem::permissions(closed, std::filesystem::perms::owner_all);  // so the folder can be removed again
}

TEST_F(TestDisk, TheFilesOfAWorkspaceAreEveryDsFileUnderItReadWholeByItsPath) {
  const auto dir = root / "ws";
  std::filesystem::create_directories(dir / "b");
  std::ofstream(dir / "z.ds", std::ios::binary) << "package z {}\r\n";
  std::ofstream(dir / "b" / "a.ds", std::ios::binary) << "package a {}\n";
  std::ofstream(dir / "notes.md") << "not a design\n";
  const drift::ds::api::Files files = drift::ds::app::Disk::files(dir.string());
  ASSERT_EQ(files.size(), 2u);
  EXPECT_EQ(files.at((dir / "b" / "a.ds").generic_string()), "package a {}\n");
  EXPECT_EQ(files.at((dir / "z.ds").generic_string()), "package z {}\r\n");  // as it is on the disk: the parser reads the line ends
}

/// A file is named with '/' on every system, Windows too (DS-917): a finding or a drawing names it alike everywhere,
/// and the files come in the same order, a/x.ds before a0.ds as '/' sorts before '0' (Windows' '\\' sorts after it).
TEST_F(TestDisk, AFileOfAWorkspaceIsNamedWithSlashesAndInTheirOrderOnEverySystem) {
  const auto dir = root / "ws";
  std::filesystem::create_directories(dir / "a");
  std::ofstream(dir / "a" / "x.ds") << "package x {}\n";
  std::ofstream(dir / "a0.ds") << "package y {}\n";
  const drift::ds::api::Files files = drift::ds::app::Disk::files(dir.string());
  ASSERT_EQ(files.size(), 2u);
  for (const auto& [name, text] : files) EXPECT_EQ(name.find('\\'), std::string::npos) << name;
  EXPECT_EQ(files.begin()->first, dir.generic_string() + "/a/x.ds");
  EXPECT_EQ(std::next(files.begin())->first, dir.generic_string() + "/a0.ds");
}

/// A file inside a folder is written as the system writes a path (DS-917): never a '\\' and a '/' in one path.
TEST_F(TestDisk, AFileInsideAFolderIsWrittenWithTheSystemsSeparator) {
  EXPECT_EQ(drift::ds::app::Disk::inside("skills", "SKILL.md"), (std::filesystem::path("skills") / "SKILL.md").string());
}

TEST_F(TestDisk, AFileOfAWorkspaceThatCannotBeReadFails) {
  const auto dir = root / "unreadable";
  std::filesystem::create_directories(dir);
  const auto locked = dir / "a.ds";
  std::ofstream(locked) << "package p {}\n";
  std::filesystem::permissions(locked, std::filesystem::perms::none);
  const bool readable = static_cast<bool>(std::ifstream(locked));
  if (!readable) EXPECT_THROW(drift::ds::app::Disk::files(dir.string()), std::runtime_error);
  std::filesystem::permissions(locked, std::filesystem::perms::owner_all);
  if (readable) GTEST_SKIP() << "this user reads any file";
}

TEST_F(TestDisk, AFileIsReadWholeAndAMissingOneIsEmpty) {
  std::ofstream(root / "a.txt", std::ios::binary) << "one\ntwo\n";
  EXPECT_TRUE(drift::ds::app::Disk::readable((root / "a.txt").string()));
  EXPECT_EQ(drift::ds::app::Disk::read((root / "a.txt").string()), "one\ntwo\n");
  EXPECT_FALSE(drift::ds::app::Disk::readable((root / "missing.txt").string()));
  EXPECT_EQ(drift::ds::app::Disk::read((root / "missing.txt").string()), "");
}

TEST_F(TestDisk, ThePageIsTitledAfterTheLastNameOfThePath) {
  EXPECT_EQ(drift::ds::app::Disk::titleOf("examples/hola"), "hola");
  EXPECT_EQ(drift::ds::app::Disk::titleOf("examples/hola//"), "hola");
  EXPECT_EQ(drift::ds::app::Disk::titleOf("design"), "design");
#ifdef _WIN32
  EXPECT_EQ(drift::ds::app::Disk::titleOf("C:\\work\\hola\\"), "hola");  // Windows' separator too (DS-917)
#endif
}

}  // namespace
