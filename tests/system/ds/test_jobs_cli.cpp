// -jN, like make (REQ-00522-1): check, export, render and query, run as a user runs ds, write at eight jobs byte for byte
// what they write at one, over DriftSpec's own design and the examples.
#include <gtest/gtest.h>

#include <cstdio>
#include <string>
#include <vector>

namespace {

/// What ds writes on stdout, and how it ended.
std::string ds(const std::string& args) {
  const std::string command = std::string(DRIFTSPEC_DS_BIN) + " " + args + " 2>/dev/null; echo \"exit $?\"";
  std::string out;
  if (FILE* p = ::popen(command.c_str(), "r")) {
    char buffer[4096];
    size_t n;
    while ((n = fread(buffer, 1, sizeof buffer, p)) > 0) out.append(buffer, n);
    ::pclose(p);
  }
  return out;
}

TEST(TestJobsCli, EveryCommandWritesAtEightJobsWhatItWritesAtOne) {
  const std::string design = std::string(DRIFTSPEC_SOURCE_DIR) + "/design";
  const std::string shop = std::string(DRIFTSPEC_EXAMPLES_DIR) + "/shop";
  const std::string hola = std::string(DRIFTSPEC_EXAMPLES_DIR) + "/hola";
  std::vector<std::string> commands;
  for (const std::string& ws : {design, shop, hola}) {
    commands.push_back("check " + ws);
    commands.push_back("check --json " + ws);
    commands.push_back("export " + ws);
    commands.push_back("query " + ws + " diagrams");
    commands.push_back("query " + ws + " coverage");
    commands.push_back("render " + ws + " -f json");
  }
  commands.push_back("render " + design + " -f html");
  commands.push_back("render " + design + " engine-modules -f svg");
  for (const auto& command : commands) {
    const std::string one = ds(command + " -j1");
    ASSERT_NE(one.find("exit "), std::string::npos) << command;  // ds ran and said how it ended
    EXPECT_EQ(ds(command + " -j8"), one) << command;
    EXPECT_EQ(ds(command), one) << command << ": no -j is one job";
    EXPECT_EQ(ds(command + " -j4000"), one) << command << ": past the machine's threads is the machine's threads";
  }
}

}  // namespace
