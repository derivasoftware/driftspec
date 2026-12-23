// @verifies VER-00282-1
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>

#include "drift/core/emit/SinkFactory.hpp"
#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/service/UseCases.hpp"

namespace {

namespace fs = std::filesystem;
using drift::ds::service::Request;

const std::string kGolden = std::string(DRIFTSPEC_SOURCE_DIR) + "/tests/system/python/golden";

std::string read(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  std::stringstream text;
  text << in.rdbuf();
  return text.str();
}

/// A golden workspace's files as an editor holds them: by the path ds reads them under, from the workspaces' folder.
drift::ds::api::Files filesOf(const std::string& ws) {
  drift::ds::api::Files out;
  const fs::path root = kGolden + "/workspaces";
  for (const auto& e : fs::recursive_directory_iterator(root / ws))
    if (e.is_regular_file() && e.path().extension() == ".ds") out[fs::relative(e.path(), root).generic_string()] = read(e.path());
  return out;
}

/// The long-lived workspace (DS-408): made over the use cases, given files by reload, running each by name.
class TestWorkspaceUseCases : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  const drift::ds::service::UseCaseFactory useCases{metamodel};

  std::string run(drift::ds::api::Workspace& ws, const std::string& name, const Request& request, bool pretty) const {
    const auto sink = drift::core::emit::SinkFactory::json(pretty);
    ws.run(name, request, *sink);
    std::string text = sink->result() + "\n";
    const std::string version = metamodel.version();
    for (std::size_t at = text.find(version); !version.empty() && at != std::string::npos; at = text.find(version, at + 9))
      text.replace(at, version.size(), "<version>");
    return text;
  }
};

TEST_F(TestWorkspaceUseCases, EachUseCaseRunThroughTheWorkspaceWritesWhatItsDoorWrites) {
  for (const std::string ws : {"small", "kinds"}) {
    const fs::path expected = kGolden + "/expected/" + ws;
    // one workspace for the session: each use case asks what it needs of the same design, held once
    drift::ds::api::Workspace workspace(useCases);
    workspace.reload(filesOf(ws));
    EXPECT_EQ(run(workspace, "check-design", {}, true), read(expected / "report.json")) << ws;
    EXPECT_EQ(run(workspace, "hand-model", {}, true), read(expected / "export.json")) << ws;
    EXPECT_EQ(run(workspace, "see-design", {{{"format", "json"}}}, true), read(expected / "scene.json")) << ws;
    EXPECT_EQ(run(workspace, "ask-model", {{{"question", "coverage"}}}, false), read(expected / "answers" / "coverage.json")) << ws;
  }
}

TEST_F(TestWorkspaceUseCases, AOneShotDrawingChecksOnlyWhatItReadsAndAUseCaseThatNeedsMoreBindsOnceMore) {
  drift::ds::api::Workspace workspace(useCases);
  workspace.reload(filesOf("small"));
  EXPECT_EQ(workspace.loads(), 0u);  // nothing loaded until a use case asks
  // a drawing: bound once, checked with the steps it reads, as DS-376's load for one diagram
  const std::string layout = run(workspace, "see-design", {{{"format", "layout"}, {"diagram", "CL_Small"}}}, false);
  EXPECT_EQ(layout, read(kGolden + "/expected/small/diagrams/CL_Small.layout.json"));
  EXPECT_EQ(workspace.loads(), 1u);
  EXPECT_TRUE(workspace.selection().has(drift::ds::check::Step::Linker));
  EXPECT_FALSE(workspace.selection().has(drift::ds::check::Step::Structure));
  // what it already ran covers another drawing: nothing loaded again
  run(workspace, "see-design", {{{"format", "cells"}, {"diagram", "CL_Small"}}}, false);
  EXPECT_EQ(workspace.loads(), 1u);
  // the check needs every step: bound once more from the files it holds, with the union
  EXPECT_EQ(run(workspace, "check-design", {}, true), read(kGolden + "/expected/small/report.json"));
  EXPECT_EQ(workspace.loads(), 2u);
  EXPECT_TRUE(workspace.selection().has(drift::ds::check::Step::Structure));
  // a reload binds once more at the next use case, with every step asked so far
  workspace.reload(filesOf("small"));
  run(workspace, "see-design", {{{"format", "layout"}, {"diagram", "CL_Small"}}}, false);
  EXPECT_EQ(workspace.loads(), 3u);
  EXPECT_TRUE(workspace.selection().has(drift::ds::check::Step::Structure));
}

// DS-1140: a held workspace tells each check what it asked (REQ-01630-1): every breach when asked, ten and a count of
// the rest otherwise, whichever came first; switching between them checks again, asking the same again does not
// @verifies VER-01630-1
TEST_F(TestWorkspaceUseCases, AHeldWorkspaceTellsEveryBreachOnlyWhenTheCheckAsksForIt) {
  std::string text = "package p {\n  requirement REQ-00001-1: A thing shall be\n  module m {\n";
  for (int c = 0; c < 12; ++c) text += "    class C" + std::to_string(c) + " { }\n";
  text += "    rule r {\n      @requirement REQ-00001-1\n      for class c in p\n      never c is class\n    }\n  }\n}\n";
  drift::ds::api::Workspace workspace(useCases);
  workspace.reload({{"ws/a.ds", text}});
  const auto told = [&](const Request& request) {
    const std::string out = run(workspace, "check-design", request, false);
    std::size_t broken = 0, more = 0;
    for (std::size_t at = out.find("E-RULE-BROKEN"); at != std::string::npos; at = out.find("E-RULE-BROKEN", at + 1)) ++broken;
    for (std::size_t at = out.find("more times"); at != std::string::npos; at = out.find("more times", at + 1)) ++more;
    return std::make_pair(broken, more);
  };
  const Request every{{{"every-breach", "true"}}};
  const std::pair<std::size_t, std::size_t> ten{11, 1}, all{12, 0};
  EXPECT_EQ(told({}), ten);
  EXPECT_EQ(told(every), all);
  EXPECT_EQ(workspace.loads(), 2u);
  EXPECT_EQ(told(every), all);
  EXPECT_EQ(workspace.loads(), 2u);  // asked the same again: nothing checked anew
  EXPECT_EQ(told({}), ten);
  EXPECT_EQ(workspace.loads(), 3u);
}

TEST_F(TestWorkspaceUseCases, AWorkspaceMadeForAnOutputChecksAtOnceAsBefore) {
  // the doors before DS-409: made for an output, loaded and checked when given files, every step for the model
  drift::ds::api::Workspace workspace = drift::ds::api::Workspace::madeFor(metamodel, filesOf("small"));
  EXPECT_EQ(workspace.loads(), 1u);
  EXPECT_TRUE(workspace.selection().has(drift::ds::check::Step::Structure));
  EXPECT_EQ(run(workspace, "check-design", {}, true), read(kGolden + "/expected/small/report.json"));
  EXPECT_EQ(workspace.loads(), 1u);  // already checked with every step
}

/// A workspace made for an output says at each reload what changed in the model since the version before it, as JSON
/// (REQ-01408-2, DS-1036): an added class and its containment; nothing when the files are the same; "null" when it is
/// asked for no delta, and from a long-lived workspace, which loads only when a use case asks.
// @verifies VER-01408-2
TEST_F(TestWorkspaceUseCases, AReloadSaysWhatChangedSinceTheVersionBeforeIt) {
  const drift::ds::api::Files files = filesOf("small");
  drift::ds::api::Workspace workspace = drift::ds::api::Workspace::madeFor(metamodel, files);
  drift::ds::api::Files grown = files;
  for (auto& [path, text] : grown) {
    const std::size_t at = text.find("    class A {\n");
    if (at != std::string::npos) text.insert(at, "    class C {\n    }\n");
  }
  workspace.reload(grown);
  const std::string delta = workspace.delta();
  EXPECT_NE(delta.find("\"entities\":{\"added\":[\"p@m::C\"],\"changed\":[]"), std::string::npos) << delta;
  EXPECT_NE(delta.find("\"from\":\"p@m\",\"kind\":\"contains\",\"qualifier\":\"\",\"to\":\"p@m::C\""), std::string::npos) << delta;
  workspace.reload(grown);
  EXPECT_EQ(workspace.delta(),
            "{\"entities\":{\"added\":[],\"changed\":[],\"moved\":[],\"removed\":[]},\"findings\":{\"added\":[],"
            "\"changed\":[],\"removed\":[]},\"relations\":{\"added\":[],\"removed\":[]}}");
  workspace.reload(files, false);
  EXPECT_EQ(workspace.delta(), "null");
  drift::ds::api::Workspace longLived(useCases);
  longLived.reload(files);
  EXPECT_EQ(longLived.delta(), "null");
}

}  // namespace
