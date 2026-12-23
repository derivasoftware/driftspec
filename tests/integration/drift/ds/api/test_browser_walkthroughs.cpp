// @verifies VER-00408-2
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>

#include "drift/ds/api/Browser.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

/// The playground plays a workspace's walkthroughs (REQ-00347-2, DS-696): its engine answers them beside the
/// diagrams, each step as the viewer's player plays it.
nlohmann::json answerOver(const std::string& example) {
  const drift::ds::model::Metamodel metamodel;
  nlohmann::json files = nlohmann::json::object();
  const std::string root = std::string(DRIFTSPEC_EXAMPLES_DIR) + "/" + example;
  for (const auto& entry : std::filesystem::recursive_directory_iterator(root)) {
    if (entry.path().extension() != ".ds") continue;
    std::ifstream in(entry.path());
    std::stringstream text;
    text << in.rdbuf();
    files[std::filesystem::relative(entry.path(), root).generic_string()] = text.str();
  }
  return nlohmann::json::parse(drift::ds::api::Browser(metamodel).answer(nlohmann::json{{"files", files}}.dump()));
}

TEST(TestBrowserWalkthroughs, TheShopsWalkthroughComesWithEachStepAsThePlayerPlaysIt) {
  const nlohmann::json answer = answerOver("shop");
  ASSERT_EQ(answer["walkthroughs"].size(), 1u);
  const auto& walk = answer["walkthroughs"][0];
  EXPECT_EQ(walk["name"], "WALK_Buy");
  ASSERT_EQ(walk["steps"].size(), 5u);
  const auto& first = walk["steps"][0];
  EXPECT_EQ(first["diagram"], "REQ_Shop");  // by name, as the answer's diagrams list it
  EXPECT_EQ(first["behaviour"], "");        // a step that shows no sequence replays nothing
  EXPECT_FALSE(first["text"].get<std::string>().empty());
  EXPECT_FALSE(first["title"].get<std::string>().empty());
  const auto& in = walk["steps"][2];
  EXPECT_EQ(in["diagram"], "SEQ_Buy");
  EXPECT_EQ(in["behaviour"], "shop@shell::buy::sequence");                         // the behaviour a sequence step replays
  EXPECT_EQ(walk["steps"][3]["behaviour"], "shop@shell::buy::sequence/sold-out");  // along the scenario it names
  for (const auto& s : walk["steps"]) {
    EXPECT_TRUE(s["focus"].is_array()) << s["title"];
    EXPECT_TRUE(s["highlight"].is_array()) << s["title"];
  }
  // and the walkthrough's diagram is still listed, so its pane exists for the page to give it a button
  bool listed = false;
  for (const auto& d : answer["diagrams"]) listed = listed || (d["id"] == "WALK_Buy" && d["kind"] == "walkthrough");
  EXPECT_TRUE(listed);
}

TEST(TestBrowserWalkthroughs, AWorkspaceWithNoWalkthroughAnswersNone) {
  const nlohmann::json answer = answerOver("hola");
  ASSERT_TRUE(answer["walkthroughs"].is_array());
  EXPECT_TRUE(answer["walkthroughs"].empty());
}

}  // namespace
