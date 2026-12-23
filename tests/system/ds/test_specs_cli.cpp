// Several workspaces read at once, each a spec (SREQ-00024-1): ds check, export and query given a workspace and --with,
// run as a user runs ds.
// @verifies SVER-00039-1
#include <gtest/gtest.h>

#include <cstdio>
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

const std::string kCore = std::string(DRIFTSPEC_SOURCE_DIR) + "/tests/specs/core";
const std::string kSpec = std::string(DRIFTSPEC_SOURCE_DIR) + "/tests/specs/spec";

class TestSpecsCli : public ::testing::Test {};

TEST_F(TestSpecsCli, TwoSpecsCheckAsOneModelWithNoFinding) {
  const std::string out = ds("check " + kSpec + " --with " + kCore);
  EXPECT_NE(out.find(" 0 findings"), std::string::npos) << out;
  EXPECT_NE(out.find("exit 0"), std::string::npos) << out;
}

TEST_F(TestSpecsCli, ASpecCheckedAloneSaysNothingOfTheSpecItWasNotGiven) {
  const std::string out = ds("check " + kSpec);
  EXPECT_NE(out.find(" 0 findings"), std::string::npos) << out;
}

TEST_F(TestSpecsCli, WithTwoSpecsAnArtefactIsNamedByItsSpec) {
  const std::string out = ds("query " + kSpec + " --with " + kCore + " relations driftspec@check::Checker");
  EXPECT_NE(out.find("driftspec:REQ-00001-1"), std::string::npos) << out;
  EXPECT_NE(out.find("driftcore:REQ-00001-1"), std::string::npos) << out;
}

TEST_F(TestSpecsCli, AWithThatIsNotAWorkspaceIsBadUsage) {
  const std::string out = ds("check " + kSpec + " --with " + kSpec + "/nowhere");
  EXPECT_NE(out.find("exit 2"), std::string::npos) << out;
}

}  // namespace
