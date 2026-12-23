// @verifies VER-00450-1
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "drift/core/emit/SinkFactory.hpp"
#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

namespace fs = std::filesystem;
using drift::ds::model::Relation;

drift::ds::api::Files filesOf(const fs::path& dir) {
  drift::ds::api::Files out;
  for (const auto& e : fs::recursive_directory_iterator(dir))
    if (e.is_regular_file() && e.path().extension() == ".ds") {
      std::ifstream in(e.path(), std::ios::binary);
      std::stringstream text;
      text << in.rdbuf();
      out[fs::relative(e.path(), dir).generic_string()] = text.str();
    }
  return out;
}

std::string written(const Relation& r) { return r.kind + " " + r.from + " " + r.to + " " + std::to_string(r.location.line); }

/// A read-only view into a loaded workspace's model is good until the workspace is next loaded (DS-735, CST-00030-1).
class TestReadOnlyViews : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  const drift::ds::api::Files files = filesOf(fs::path(DRIFTSPEC_EXAMPLES_DIR) / "hola");
};

TEST_F(TestReadOnlyViews, AViewSaysTheSameUntilTheWorkspaceIsReloaded) {
  drift::ds::api::Workspace ws = drift::ds::api::Workspace::madeFor(metamodel, files);
  std::vector<const Relation*> views;
  std::vector<std::string> said;
  ws.model().index().visitAll([&](const Relation& r) {
    views.push_back(&r);
    said.push_back(written(r));
  });
  ASSERT_GT(views.size(), 10u);
  // every read-only question a door asks of the workspace
  (void)ws.exportModel();
  (void)ws.report();
  for (const auto& pair : ws.model().entities()) {
    (void)ws.from(pair.first);
    (void)ws.to(pair.first);
    (void)ws.members(pair.first);
  }
  for (std::size_t i = 0; i < views.size(); ++i) EXPECT_EQ(written(*views[i]), said[i]) << i;
}

TEST_F(TestReadOnlyViews, AWalkInPlaceChangesNothingInTheModel) {
  const drift::ds::api::Workspace ws = drift::ds::api::Workspace::madeFor(metamodel, files);
  const std::string before = ws.exportModel();
  std::size_t walked = 0;
  ws.model().index().visitAll([&](const Relation&) { ++walked; });
  ws.model().index().visitOfKind("contains", [&](const Relation& r) { EXPECT_EQ(r.kind, "contains"); });
  EXPECT_EQ(walked, ws.model().index().count());
  // what reaches a few identities is what the whole walk finds reaching them, each once, in the same order (DS-929)
  const std::set<std::string> ids = {"hola@core::Greeter", "hola@core", "hola@shell"};
  std::vector<std::string> reaching, filtered;
  ws.model().index().visitReaching(ids, [&](const Relation& r) { reaching.push_back(written(r)); });
  ws.model().index().visitAll([&](const Relation& r) {
    if (ids.count(r.to)) filtered.push_back(written(r));
  });
  EXPECT_FALSE(reaching.empty());
  EXPECT_EQ(reaching, filtered);
  EXPECT_EQ(ws.exportModel(), before);
}

}  // namespace
