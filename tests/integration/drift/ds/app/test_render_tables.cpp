#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/ds/app/CommandLine.hpp"

namespace {

/// ds render -f csv and -f md over a workspace (DS-195): the requirements its requirement diagram shows, or every one,
/// and a diagram it does not draw ends as no-diagram.
class TestRenderTables : public ::testing::Test {
 protected:
  const std::string hola = std::string(DRIFTSPEC_EXAMPLES_DIR) + "/hola";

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

  static std::size_t lines(const std::string& text) {
    std::size_t n = 0;
    for (const char c : text) n += c == '\n';
    return n;
  }
};

/// A requirement diagram selects fewer rows than the whole, each a row of the CSV and of the table; an unknown diagram
/// is no-diagram, exit 1, and nothing written.
// @verifies VER-01512-1
TEST_F(TestRenderTables, ARequirementDiagramSelectsItsRequirementsAsCsvAndAsAMarkdownTable) {
  const Ran whole = run({"ds", "render", hola, "-f", "csv"});
  ASSERT_EQ(whole.code, 0) << whole.err;
  const Ran shown = run({"ds", "render", hola, "REQ_Hola", "-f", "csv"});
  ASSERT_EQ(shown.code, 0) << shown.err;
  EXPECT_EQ(shown.out.rfind("id,kind,title,status,refines,realised by,verified by\r\n", 0), 0u) << shown.out;
  EXPECT_GT(lines(shown.out), 1u);
  EXPECT_LE(lines(shown.out), lines(whole.out));
  const Ran table = run({"ds", "render", hola, "REQ_Hola", "-f", "md"});
  ASSERT_EQ(table.code, 0) << table.err;
  EXPECT_EQ(lines(table.out), lines(shown.out) + 1);  // the delimiter row
  const Ran none = run({"ds", "render", hola, "REQ_None", "-f", "csv"});
  EXPECT_EQ(none.code, 1);
  EXPECT_TRUE(none.out.empty());
  EXPECT_NE(none.err.find("no diagram named REQ_None"), std::string::npos) << none.err;
}

}  // namespace
