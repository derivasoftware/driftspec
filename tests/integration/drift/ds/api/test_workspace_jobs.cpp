#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

namespace fs = std::filesystem;

drift::ds::api::Files filesOf(const std::string& dir) {
  drift::ds::api::Files out;
  for (const auto& e : fs::recursive_directory_iterator(dir)) {
    if (!e.is_regular_file() || e.path().extension() != ".ds") continue;
    std::ifstream in(e.path(), std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    out[e.path().string()] = text.str();
  }
  return out;
}

/// A workspace made for N jobs parses its files through driftcore's executor of N (REQ-00522-1): its report, its
/// export and its viewer page are byte for byte those of one job, over DriftSpec's own design and an example; a
/// reload at eight jobs is too.
// @verifies VER-00728-1
TEST(TestWorkspaceJobs, AWorkspaceOfAnyJobsGivesWhatOneJobGives) {
  const drift::ds::model::Metamodel metamodel;
  for (const std::string dir : {std::string(DRIFTSPEC_SOURCE_DIR) + "/design", std::string(DRIFTSPEC_EXAMPLES_DIR) + "/shop"}) {
    const drift::ds::api::Files files = filesOf(dir);
    const auto one = drift::ds::api::Workspace::madeFor(metamodel, files, drift::ds::api::Output::Viewer, "", 1);
    for (const std::size_t jobs : {2u, 8u, 4000u}) {
      auto many = drift::ds::api::Workspace::madeFor(metamodel, files, drift::ds::api::Output::Viewer, "", jobs);
      EXPECT_EQ(many.report(), one.report()) << dir << " at " << jobs;
      EXPECT_EQ(many.exportModel(), one.exportModel()) << dir << " at " << jobs;
      EXPECT_EQ(many.page("design", {}), one.page("design", {})) << dir << " at " << jobs;
      many.reload(files);  // the same files again: nothing parsed anew, the same answers
      EXPECT_EQ(many.report(), one.report()) << dir << " reloaded at " << jobs;
    }
  }
}

}  // namespace
