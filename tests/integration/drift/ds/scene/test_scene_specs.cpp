// @verifies VER-01725-1
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/scene/Scene.hpp"

namespace {

/// The scene of several workspaces read together names each one by its root (REQ-01725-1, DS-952), so the viewer
/// tells a workspace from a box at the top of one; a workspace read alone names none.
class TestSceneSpecs : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;

  static std::string package(const std::string& name) { return "package " + name + " {\n  module m {\n    class C {\n    }\n  }\n}\n"; }
  std::vector<std::string> specsOf(const drift::ds::api::Files& files, const std::vector<std::string>& folders) const {
    const auto workspace =
        drift::ds::api::Workspace::madeFor(metamodel, files, drift::ds::api::Output::Viewer, "", 1, folders.front(), "", folders);
    return drift::ds::scene::Scene(workspace.model(), metamodel).build().specs;
  }
};

TEST_F(TestSceneSpecs, TwoWorkspacesAreNamedByTheirRootsInTheOrderGiven) {
  const drift::ds::api::Files files{{"spec/design/shop.ds", package("shop")}, {"core/design/bank.ds", package("bank")}};
  EXPECT_EQ(specsOf(files, {"spec/design", "core/design"}), (std::vector<std::string>{"shop", "bank"}));
  EXPECT_EQ(specsOf(files, {"core/design", "spec/design"}), (std::vector<std::string>{"bank", "shop"}));
}

TEST_F(TestSceneSpecs, OneWorkspaceWithTwoPackagesAtTheTopNamesNone) {
  const drift::ds::api::Files files{{"spec/design/shop.ds", package("shop")}, {"spec/design/bank.ds", package("bank")}};
  EXPECT_TRUE(specsOf(files, {"spec/design"}).empty());
}

}  // namespace
