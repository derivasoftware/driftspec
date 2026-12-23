// @verifies VER-00094-4
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>

#include "drift/core/emit/NotImplemented.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/api/Api.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// The engine in process over examples/hola (REQ-00085-2): the texts an editor holds win over the
/// disk, a diagram draws as text or as its render-IR, the viewer opens framed where it is asked.
class TestApiOverHola : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::api::Files files;

  void SetUp() override {
    const std::string root = std::string(DRIFTSPEC_EXAMPLES_DIR) + "/hola";
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root)) {
      if (entry.path().extension() != ".ds") continue;
      std::ifstream in(entry.path());
      std::stringstream text;
      text << in.rdbuf();
      files[entry.path().generic_string()] = text.str();  // with /, as an editor names them on every system
    }
  }
};

TEST_F(TestApiOverHola, TheExampleChecksCleanAsTheCommandLineSays) {
  const auto out = nlohmann::json::parse(drift::ds::api::Api(metamodel).check(files));
  EXPECT_TRUE(out["findings"].empty());
  EXPECT_EQ(out["errors"], 0);
}

TEST_F(TestApiOverHola, TheApiReturnsTheReportTheCommandLinePrints) {
  // the command line loads the directory and prints Api::report; the Api loads the texts: one report (DS-120)
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  const auto cli = nlohmann::json::parse(drift::ds::api::Api(metamodel).report(
      drift::ds::api::Api(metamodel).load(parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/artefacts"))));
  drift::ds::api::Files texts;
  for (const auto& entry : std::filesystem::recursive_directory_iterator(std::string(DRIFTSPEC_CORPUS_DIR) + "/artefacts")) {
    if (entry.path().extension() != ".ds") continue;
    std::ifstream in(entry.path());
    std::stringstream text;
    text << in.rdbuf();
    texts[entry.path().string()] = text.str();
  }
  const auto api = nlohmann::json::parse(drift::ds::api::Api(metamodel).check(texts));
  for (const char* count : {"entities", "expected", "relations", "errors"}) EXPECT_EQ(api[count], cli[count]) << count;
  EXPECT_GT(cli["errors"].get<int>(), 0);  // a workspace with findings, so the comparison says something
  EXPECT_EQ(api["findings"].size(), cli["findings"].size());
}

TEST_F(TestApiOverHola, TheModelOfTheExampleExportsByIdentity) {
  const auto out = nlohmann::json::parse(drift::ds::api::Api(metamodel).exportModel(files));
  bool greeter = false;
  for (const auto& e : out["entities"]) greeter |= e["id"] == "hola@core::Greeter" && e["kind"] == "class";
  EXPECT_TRUE(greeter);
}

TEST_F(TestApiOverHola, AnUnsavedBufferIsCheckedAsItIsTyped) {
  for (auto& f : files)
    if (f.first.find("Greeter.ds") != std::string::npos) f.second.replace(f.second.find("class Greeter"), 5, "clas");
  const auto out = nlohmann::json::parse(drift::ds::api::Api(metamodel).check(files));
  bool syntax = false;  // where the buffer stops parsing, in the buffer's own file
  for (const auto& f : out["findings"])
    syntax |= f["code"] == "E-SYNTAX" && f["location"]["file"].get<std::string>().find("Greeter.ds") != std::string::npos;
  EXPECT_TRUE(syntax);
}

TEST_F(TestApiOverHola, ADiagramDrawsAsTextOrAsItsRenderIr) {
  EXPECT_NE(drift::ds::api::Api(metamodel).render(files, "CL_Hola", "text", 120).find("Greeter"), std::string::npos);
  EXPECT_FALSE(nlohmann::json::parse(drift::ds::api::Api(metamodel).render(files, "CL_Hola", "ir", 0)).is_discarded());
  EXPECT_EQ(drift::ds::api::Api(metamodel).render(files, "NoSuchDiagram", "text", 0), "");
}

// @verifies VER-00226-2
TEST_F(TestApiOverHola, ADiagramAskedInAFormatItHasNoWriterForFailsNotImplemented) {
  // a pair ds does not write is said as the workspace says it (DS-398), before anything is drawn, and never drawn as
  // text instead (DS-453)
  for (const std::string diagram : {"CL_Hola", "NoSuchDiagram"}) {
    try {
      (void)drift::ds::api::Api(metamodel).render(files, diagram, "yaml", 0);
      FAIL() << diagram << " was drawn in yaml";
    } catch (const drift::core::emit::NotImplemented& e) {
      EXPECT_EQ(e.document(), "diagram") << diagram;
      EXPECT_EQ(e.technology(), "yaml") << diagram;
      EXPECT_EQ(std::string(e.what()), "the diagram is not written in yaml; there is: cells ir layout svg text") << diagram;
    }
  }
}

TEST_F(TestApiOverHola, TheViewerOpensFramedOnWhatItIsAsked) {
  const std::string page = drift::ds::api::Api(metamodel).page(files, "hola", {"hola@core::Greeter"});
  EXPECT_NE(page.find("const PACKED='"), std::string::npos);
  EXPECT_NE(page.find("const FOCUS=[\"hola@core::Greeter\"];"), std::string::npos);
}

TEST_F(TestApiOverHola, WhatTheGrammarTakesWhereAnEditorAsksInTheExample) {
  std::string greeter;
  for (const auto& f : files)
    if (f.first.find("core/Greeter.ds") != std::string::npos) greeter = f.second;
  ASSERT_FALSE(greeter.empty());
  int line = 0;  // counted from 0, as an editor does: the line after the class opens, where a member goes
  for (size_t i = 0; i < greeter.find("class Greeter"); ++i) line += greeter[i] == '\n';
  const auto words = nlohmann::json::parse(drift::ds::api::Api::expectedAt(greeter, line + 1, 0));
  const auto has = [&](const std::string& w) { return std::find(words.begin(), words.end(), w) != words.end(); };
  EXPECT_TRUE(has("@annotation"));  // what a class holds
  EXPECT_TRUE(has("requirement"));
  EXPECT_FALSE(has("module"));  // and not what a package holds
}

}  // namespace
