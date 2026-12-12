#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>
#include <string>
#include <system_error>

#include "drift/ds/app/Output.hpp"

namespace {

/// Where a command writes what it was asked for (DS-283, DS-409): the file -o names, or stdout.
class Outputs : public ::testing::Test {
 protected:
  std::filesystem::path root;

  void SetUp() override {
    root = std::filesystem::path(::testing::TempDir()) /
           (std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()) + "-" + std::to_string(std::random_device{}()));
    std::filesystem::create_directories(root);
  }
  // removed whatever a test left unreadable; a folder of its own per run, so none is shared (DS-1156)
  void TearDown() override {
    std::error_code left;
    std::filesystem::remove_all(root, left);
  }

  static std::string contents(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::stringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
  }
};

class TestOutput : public Outputs {};

TEST_F(TestOutput, TheTextAndItsEndGoToTheFileNamedOrToStdout) {
  EXPECT_TRUE(drift::ds::app::Output((root / "out.json").string()).write("{}", "\n"));
  EXPECT_EQ(contents(root / "out.json"), "{}\n");
  EXPECT_TRUE(drift::ds::app::Output((root / "out.json").string()).write("a\r\nb"));  // written again, whole, as bytes
  EXPECT_EQ(contents(root / "out.json"), "a\r\nb");
  ::testing::internal::CaptureStdout();
  EXPECT_TRUE(drift::ds::app::Output().write("to stdout", "\n"));
  EXPECT_EQ(::testing::internal::GetCapturedStdout(), "to stdout\n");
}

TEST_F(TestOutput, AFileThatCannotBeWrittenIsNotWritten) {
  const drift::ds::app::Output output((root / "no-such-dir" / "out.txt").string());
  EXPECT_FALSE(output.write("x"));
  EXPECT_EQ(output.file(), (root / "no-such-dir" / "out.txt").string());
  EXPECT_FALSE(std::filesystem::exists(root / "no-such-dir"));
}

}  // namespace
