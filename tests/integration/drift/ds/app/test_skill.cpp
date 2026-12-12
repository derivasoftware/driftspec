#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <random>
#include <string>
#include <system_error>
#include <vector>

#include "drift/ds/app/CommandLine.hpp"
#include "drift/ds/model/Manual.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

/// ds skill (DS-898): a skill on how to use ds, made from ds manual, printed for an agent to put where it decides or
/// installed as SKILL.md in ~/.claude/skills/driftspec, or in the folder --dir names. The command line run in process.
class TestSkill : public ::testing::Test {
 protected:
  std::filesystem::path root;
  const drift::ds::model::Metamodel metamodel;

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

  static std::string read(const std::filesystem::path& file) {
    std::ifstream in(file);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  }
};

/// An environment variable set for one test and put back after it, set or unset as it was.
class Env {
 public:
  Env(const char* name, const char* value) : name_(name) {
    if (const char* was = std::getenv(name)) was_ = was;
    put(name, value);
  }
  ~Env() { put(name_, was_ ? was_->c_str() : nullptr); }

 private:
  /// `name` set to `value`, or unset when it is none: POSIX's setenv, or Windows' _putenv_s, where "" unsets (DS-915).
  static void put(const char* name, const char* value) {
#ifdef _WIN32
    _putenv_s(name, value ? value : "");
#else
    if (value)
      setenv(name, value, 1);
    else
      unsetenv(name);
#endif
  }
  const char* name_;
  std::optional<std::string> was_;
};

TEST_F(TestSkill, ThePrintedSkillIsTheManualsOwnPagesUnderANameAndADescription) {
  const Ran printed = run({"ds", "skill", "print"});
  ASSERT_EQ(printed.code, 0) << printed.err;
  EXPECT_EQ(printed.err, "");
  EXPECT_EQ(printed.out.rfind("---\nname: driftspec\ndescription: ", 0), 0u) << printed.out.substr(0, 200);
  EXPECT_NE(printed.out.find("\n---\n"), std::string::npos) << "the front matter closes";
  const drift::ds::model::Manual manual(metamodel);
  EXPECT_EQ(printed.out, manual.skill());
  for (const std::string topic : {"using", "commands", ""})
    EXPECT_NE(printed.out.find(manual.page(topic)), std::string::npos) << "the skill holds the page of '" << topic << "' as it is";
  EXPECT_NE(printed.out.find("ds skill install [--dir PATH]"), std::string::npos) << "the commands it lists are every command";
  EXPECT_EQ(run({"ds", "manual", "skill"}).out, printed.out) << "ds manual skill is the same page";
}

TEST_F(TestSkill, InstallWritesSkillMdInTheFolderDirNamesAndMakesItWhenMissing) {
  const auto dir = root / "agents" / "skills" / "driftspec";
  const Ran installed = run({"ds", "skill", "install", "--dir", dir.string()});
  ASSERT_EQ(installed.code, 0) << installed.err;
  EXPECT_EQ(installed.out, (dir / "SKILL.md").string() + "\n") << "it says where it wrote";
  EXPECT_EQ(read(dir / "SKILL.md"), run({"ds", "skill", "print"}).out);
  std::ofstream(dir / "SKILL.md") << "an older skill\n";  // one already there is replaced, as the help says
  EXPECT_EQ(run({"ds", "skill", "install", "--dir", dir.string()}).code, 0);
  EXPECT_EQ(read(dir / "SKILL.md"), run({"ds", "skill", "print"}).out);
}

TEST_F(TestSkill, InstallWithoutDirWritesItUnderTheHomeFolderForClaude) {
  const auto home = root / "home";
  const Env env("HOME", home.string().c_str());
  const Ran installed = run({"ds", "skill", "install"});
  ASSERT_EQ(installed.code, 0) << installed.err;
  const auto file = home / ".claude" / "skills" / "driftspec" / "SKILL.md";
  EXPECT_EQ(installed.out, file.string() + "\n");
  EXPECT_EQ(read(file), run({"ds", "skill", "print"}).out);
}

TEST_F(TestSkill, AFolderThatCannotBeMadeEndsInOneAndSaysWhichFile) {
  std::ofstream(root / "a-file") << "not a folder\n";
  const auto dir = root / "a-file" / "skills";
  const Ran installed = run({"ds", "skill", "install", "--dir", dir.string()});
  EXPECT_EQ(installed.code, 1);
  EXPECT_EQ(installed.err, "cannot write " + (dir / "SKILL.md").string() + "\n");
  EXPECT_EQ(installed.out, "");
}

TEST_F(TestSkill, NoHomeFolderAndNoDirIsBadUsage) {
  const Env home("HOME", nullptr);
  const Env profile("USERPROFILE", nullptr);
  const Ran installed = run({"ds", "skill", "install"});
  EXPECT_EQ(installed.code, 2);
  EXPECT_NE(installed.err.find("say where with --dir"), std::string::npos) << installed.err;
}

TEST_F(TestSkill, SkillAloneOrWithAnotherWordIsBadUsage) {
  EXPECT_EQ(run({"ds", "skill"}).code, 2);
  EXPECT_EQ(run({"ds", "skill", "write"}).code, 2);
}

}  // namespace
