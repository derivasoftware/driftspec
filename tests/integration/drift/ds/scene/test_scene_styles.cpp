// @verifies VER-01748-1
#include <gtest/gtest.h>

#include <map>
#include <string>
#include <vector>

#include "drift/core/emit/SinkFactory.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/core/scene/StyleLayer.hpp"
#include "drift/ds/api/Api.hpp"
#include "drift/ds/bind/Fragments.hpp"
#include "drift/ds/check/Selection.hpp"
#include "drift/ds/format/DescriptionFactory.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/scene/Scene.hpp"
#include "drift/ds/service/UseCases.hpp"
#include "nlohmann/json.hpp"

namespace {

using drift::core::scene::SceneDocument;
using drift::core::scene::StyleLayer;
using drift::core::scene::StyleSource;
using Files = std::map<std::string, std::string>;

/// A design's style blocks (DS-1336): each kept whole with its file and line, the design's layer of the scene's rules,
/// which driftcore reads and resolves; a rule it leaves out is an error of check, and render warns of what the rules
/// leave to say (REQ-01748-1).
class TestSceneStyles : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;

  std::vector<drift::core::parse::ParsedFile> parsed(const Files& files) const {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    std::vector<drift::core::parse::ParsedFile> out;
    for (const auto& [path, text] : files) out.push_back(parser.parseText(path, text));
    return out;
  }

  /// The files bound and checked, read as the workspaces `specs`, the first the reader's.
  drift::ds::model::Model modelOf(const Files& files, const std::vector<std::string>& specs = {}) const {
    const drift::ds::api::Api api(metamodel);
    return api.checked(api.bound(parsed(files), specs), drift::ds::check::Selection::every());
  }

  SceneDocument sceneOf(const drift::ds::model::Model& model) const { return drift::ds::scene::Scene(model, metamodel).build(); }

  static std::vector<std::string> codes(const drift::ds::model::Model& model, const std::string& code) {
    std::vector<std::string> out;
    for (const auto& f : model.findings())
      if (f.code == code) out.push_back(f.location.file + ":" + std::to_string(f.location.line) + " " + f.message);
    return out;
  }

  const std::string shop =
      "package shop {\n  module cart {\n    class Cart {\n      - lines: int\n    }\n  }\n  module pay {\n    class Card {\n    }\n  "
      "}\n}\n";
};

/// A style block parses at the top of a file, beside packages and diagrams, its body one piece of text up to its closing
/// brace whatever it holds; inside a package it is no block of the language.
TEST_F(TestSceneStyles, AStyleBlockParsesAtTheTopOfAFileAsOnePieceOfText) {
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  const auto file =
      parser.parseText("s.ds", "style {\n  id \"a: b\": layout table   // a note\n  link realises: draw arrow,\n    color #4f8f7a\n}\n" +
                                   shop + "style {}\n");
  EXPECT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
  EXPECT_EQ(modelOf({{"s.ds", "style {\n  id \"a: b\": layout table   // a note\n}\n" + shop + "style {}\n"}}).styles().size(), 2u);
  EXPECT_TRUE(parser.parseText("in.ds", "package shop {\n  style {\n    id shop: dim\n  }\n}\n").hasSyntaxErrors);
}

/// The design's sources of a scene, ds's layer before them aside (DS-1337).
std::vector<StyleSource> designOf(const SceneDocument& doc) {
  std::vector<StyleSource> out;
  for (const auto& s : doc.styles)
    if (s.layer == StyleLayer::Design) out.push_back(s);
  return out;
}

/// The rules written of one layer, by its word.
std::vector<nlohmann::json> rulesOf(const nlohmann::json& written, const std::string& layer) {
  std::vector<nlohmann::json> out;
  for (const auto& r : written["looks"]["rules"])
    if (r[0] == layer) out.push_back(r);
  return out;
}

/// A block is kept whole, from just after its opening brace, with its file and the line of that brace: the design's
/// layer of the scene, which driftcore resolves into the looks the scene writes.
TEST_F(TestSceneStyles, AStyleBlockIsKeptWholeWithItsFileAndLineAndReachesTheScene) {
  const auto model = modelOf({{"design/shop.ds", shop}, {"design/style.ds", "// the look\nstyle {\n  in shop@pay: dim\n}\n"}});
  ASSERT_EQ(model.styles().size(), 1u);
  EXPECT_EQ(model.styles()[0].text, "\n  in shop@pay: dim\n");
  const SceneDocument doc = sceneOf(model);
  const auto design = designOf(doc);
  ASSERT_EQ(design.size(), 1u);
  EXPECT_EQ(design[0].file, "design/style.ds");
  EXPECT_EQ(design[0].line, 2);
  EXPECT_EQ(design[0].text, "\n  in shop@pay: dim\n");
  const auto sink = drift::core::emit::SinkFactory::json(false);
  drift::ds::format::DescriptionFactory::scene(doc)->describe(*sink);
  const auto written = nlohmann::json::parse(sink->result());
  EXPECT_EQ(written["looks"]["sources"].back(), nlohmann::json::parse(R"(["design","design/style.ds",2,"\n  in shop@pay: dim\n"])"));
  ASSERT_EQ(rulesOf(written, "design").size(), 1u);
  EXPECT_EQ(rulesOf(written, "design")[0], nlohmann::json::parse(R"(["design","design/style.ds",3,"in shop@pay"])"));
  EXPECT_TRUE(codes(model, "E-STYLE-RULE").empty());
  // a design without a block carries ds's layer alone (DS-1337)
  EXPECT_TRUE(designOf(sceneOf(modelOf({{"design/shop.ds", shop}}))).empty());
}

/// Several blocks are the design's layer by file and line; with several workspaces read, the reader's own come last,
/// so they win within the layer.
TEST_F(TestSceneStyles, TheBlocksGoByFileAndLineAndTheReadersWorkspaceLast) {
  const Files files = {{"me/b.ds", "style {\n  id shop@cart: bold\n}\nstyle {\n  id shop@cart: italic\n}\n"},
                       {"me/a.ds", shop + "style {\n  id shop@pay: dim\n}\n"},
                       {"lib/l.ds", "package lib {\n}\nstyle {\n  id shop@cart: dim\n}\n"}};
  std::vector<std::string> order;
  for (const auto& s : designOf(sceneOf(modelOf(files)))) order.push_back(s.file + ":" + std::to_string(s.line));
  EXPECT_EQ(order, (std::vector<std::string>{"lib/l.ds:3", "me/a.ds:12", "me/b.ds:1", "me/b.ds:4"}));
  order.clear();
  for (const auto& s : designOf(sceneOf(modelOf(files, {"me", "lib"})))) order.push_back(s.file + ":" + std::to_string(s.line));
  EXPECT_EQ(order, (std::vector<std::string>{"lib/l.ds:3", "me/a.ds:12", "me/b.ds:1", "me/b.ds:4"}));
  order.clear();
  for (const auto& s : designOf(sceneOf(modelOf(files, {"lib", "me"})))) order.push_back(s.file + ":" + std::to_string(s.line));
  EXPECT_EQ(order, (std::vector<std::string>{"me/a.ds:12", "me/b.ds:1", "me/b.ds:4", "lib/l.ds:3"}));
}

/// A rule driftcore cannot read is an error of check where it is written, E-STYLE-RULE with driftcore's words; the
/// other rules of the block are read, and the file's other findings are as before.
TEST_F(TestSceneStyles, ARuleThatCannotBeReadIsAnErrorWhereItIsWritten) {
  const auto model = modelOf({{"design/shop.ds", shop},
                              {"design/style.ds", "style {\n  in shop@pay: dim\n  colour shop@cart: bold\n  id shop@cart: glow yes\n}\n"}});
  const auto found = codes(model, "E-STYLE-RULE");
  ASSERT_EQ(found.size(), 2u);
  EXPECT_EQ(found[0].substr(0, 18), "design/style.ds:3 ");
  EXPECT_EQ(found[1].substr(0, 18), "design/style.ds:4 ");
  for (const auto& f : model.findings())
    if (f.code == "E-STYLE-RULE") EXPECT_EQ(f.severity, drift::ds::model::Severity::error);
  const SceneDocument doc = sceneOf(model);
  ASSERT_EQ(designOf(doc).size(), 1u);
  const auto sink = drift::core::emit::SinkFactory::json(false);
  drift::ds::format::DescriptionFactory::scene(doc)->describe(*sink);
  const auto written = nlohmann::json::parse(sink->result());
  EXPECT_EQ(rulesOf(written, "design").size(), 1u);
  EXPECT_EQ(written["looks"]["problems"].size(), 2u);
}

/// render writes the scene with what its rules leave to say: each rule left out, then each that matches nothing, a line
/// each with its file and line; a scene with no rules, or none to say, says nothing.
TEST_F(TestSceneStyles, RenderWarnsOfARuleLeftOutAndOneThatMatchesNothing) {
  const auto model =
      modelOf({{"design/shop.ds", shop}, {"design/style.ds", "style {\n  in shop@pay: dim\n  id shop@gone: bold\n  role thing: dim\n}\n"}});
  const std::string said = drift::ds::service::SeeDesign::warnings(sceneOf(model));
  EXPECT_NE(said.find("warning: design/style.ds:4: "), std::string::npos) << said;
  EXPECT_NE(said.find("warning: design/style.ds:3: the rule \"id shop@gone\" matches nothing"), std::string::npos) << said;
  EXPECT_LT(said.find("style.ds:4"), said.find("style.ds:3")) << said;
  EXPECT_EQ(said.find("in shop@pay"), std::string::npos) << said;
  EXPECT_EQ(drift::ds::service::SeeDesign::warnings(sceneOf(modelOf({{"design/shop.ds", shop}}))), "");
  EXPECT_EQ(drift::ds::service::SeeDesign::warnings(sceneOf(modelOf({{"design/shop.ds", shop + "style {\n  id shop@cart: bold\n}\n"}}))),
            "");
}

/// A file read again from the fragment its binding left keeps its blocks, and its errors, as binding it does.
TEST_F(TestSceneStyles, AFileWrittenAgainFromItsFragmentKeepsItsBlocks) {
  const drift::ds::api::Api api(metamodel);
  drift::ds::bind::Fragments fragments;
  const auto read = parsed({{"design/shop.ds", shop}, {"design/style.ds", "style {\n  in shop@pay: dim\n  colour x: bold\n}\n"}});
  const auto first = api.checked(api.bound(read, {}, fragments), drift::ds::check::Selection::every());
  const auto again = api.checked(api.bound(read, {}, fragments), drift::ds::check::Selection::every());
  EXPECT_EQ(fragments.replayed(), 2u);
  ASSERT_EQ(again.styles().size(), 1u);
  EXPECT_EQ(again.styles()[0].text, first.styles()[0].text);
  EXPECT_EQ(again.styles()[0].location.line, first.styles()[0].location.line);
  EXPECT_EQ(codes(again, "E-STYLE-RULE"), codes(first, "E-STYLE-RULE"));
  EXPECT_EQ(codes(again, "E-STYLE-RULE").size(), 1u);
}

}  // namespace
