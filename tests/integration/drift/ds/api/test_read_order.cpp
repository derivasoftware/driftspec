// @verifies VER-01451-1
#include <gtest/gtest.h>

#include <map>
#include <string>

#include "drift/core/emit/SinkFactory.hpp"
#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/service/UseCases.hpp"

namespace {

using drift::ds::service::Request;

// A module reopened in three files, its language said in the one read last, and classes that refer to one another
// across the files: what one file relates, the linker resolves only once every file is read (DS-349). The package
// says its language in a.ds: a box that says nothing anywhere is where the first file by path has it, and renaming
// the files moves that on purpose.
const std::map<std::string, std::string> kFiles = {
    {"a.ds",
     "package p {\n  language: cpp\n  module m {\n    class Order {\n      - refs lines: Line\n      - refs paid: Payment\n    }\n  "
     "}\n}\n"},
    {"b.ds", "package p {\n  module m {\n    class Line {\n      - refs order: Order\n    }\n  }\n}\n"},
    {"c.ds",
     "package p {\n  module m {\n    language: python\n    class Payment : Line {\n      - refs order: Order\n    }\n  }\n}\n"
     "diagram CL_M {\n  kind: class\n  include: p@m::*\n}\n"},
};

/// The same files under names that sort the other way round: c.ds is read first, a.ds last.
std::string renamed(const std::string& path) {
  static const std::map<std::string, std::string> to = {{"a.ds", "z3.ds"}, {"b.ds", "z2.ds"}, {"c.ds", "z1.ds"}};
  return to.at(path);
}

/// What a use case writes, the renamed files named back as they were written.
std::string run(const drift::ds::service::UseCaseFactory& useCases, bool reversed, const std::string& name, const Request& request) {
  drift::ds::api::Files files;
  for (const auto& [path, text] : kFiles) files[reversed ? renamed(path) : path] = text;
  drift::ds::api::Workspace workspace(useCases);
  workspace.reload(files);
  const auto sink = drift::core::emit::SinkFactory::json(true);
  workspace.run(name, request, *sink);
  std::string out = sink->result();
  if (reversed)
    for (const auto& [path, text] : kFiles)
      for (std::size_t at = out.find(renamed(path)); at != std::string::npos; at = out.find(renamed(path), at + path.size()))
        out.replace(at, renamed(path).size(), path);
  return out;
}

class TestReadOrder : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  const drift::ds::service::UseCaseFactory useCases{metamodel};
};

TEST_F(TestReadOrder, TheSameModelWritesTheSameExportWhateverOrderItsFilesAreReadIn) {
  EXPECT_EQ(run(useCases, false, "hand-model", {}), run(useCases, true, "hand-model", {}));
}

TEST_F(TestReadOrder, TheSameModelDrawsTheSameDiagramWhateverOrderItsFilesAreReadIn) {
  // the edges come in the model's order, and their order is the layout's input
  for (const std::string format : {"ir", "layout"}) {
    const Request drawing{{{"diagram", "CL_M"}, {"format", format}}};
    EXPECT_EQ(run(useCases, false, "see-design", drawing), run(useCases, true, "see-design", drawing)) << format;
  }
}

TEST_F(TestReadOrder, AReopenedModuleIsWhereItsLanguageIsSaid) {
  // c.ds says the module's language: it is located there, whichever file is read first
  const std::string forward = run(useCases, false, "hand-model", {});
  const std::size_t at = forward.find("\"id\": \"p@m\"");
  ASSERT_NE(at, std::string::npos);
  const std::size_t file = forward.find("\"file\": ", at);
  ASSERT_NE(file, std::string::npos);
  EXPECT_EQ(forward.substr(file, 14), "\"file\": \"c.ds\"") << forward.substr(at, 400);
}

}  // namespace
