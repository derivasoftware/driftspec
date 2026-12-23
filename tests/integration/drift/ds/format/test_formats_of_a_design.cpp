// @verifies VER-00115-2
#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#include <string>

#include "drift/core/emit/JsonSink.hpp"
#include "drift/core/emit/SinkFactory.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/core/render/Svg.hpp"
#include "drift/core/render/Text.hpp"
#include "drift/core/theme/Theme.hpp"
#include "drift/ds/api/Api.hpp"
#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/check/Report.hpp"
#include "drift/ds/format/DescriptionFactory.hpp"
#include "drift/ds/format/FormatFactory.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/query/Query.hpp"
#include "drift/ds/render/Look.hpp"
#include "drift/ds/scene/Scene.hpp"

namespace {

/// The style the drawings are written in, made once for the file (DS-393).
// built on first use, not when the executable starts: a test reaches the theme only if it uses it (DS-473)
const drift::ds::render::Look& look() {
  static const drift::ds::render::Look built;
  return built;
}
const drift::core::theme::Theme& theme() { return look().theme(); }

/// Every output of ds is a document (REQ-00106-4), here over examples/hola: the document comes from the design; it
/// is described into the sink of the technology named, or written by the writer named, and neither reads the model.
class TestFormatsOfADesign : public ::testing::Test {
 protected:
  drift::ds::api::Files files;
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void SetUp() override {
    const std::string root = std::string(DRIFTSPEC_EXAMPLES_DIR) + "/hola";
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root)) {
      if (entry.path().extension() != ".ds") continue;
      std::ifstream in(entry.path());
      std::stringstream text;
      text << in.rdbuf();
      files[entry.path().string()] = text.str();
    }
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    model = drift::ds::api::Api(metamodel).load(parser.parseDirectory(root));
  }
};

/// The scene of the design, written by each of its formats.
class TestSceneFormatsOfADesign : public TestFormatsOfADesign {};

TEST_F(TestSceneFormatsOfADesign, EachFormatFoundByItsNameWritesTheSceneOfTheDesign) {
  const drift::core::scene::SceneDocument scene = drift::ds::scene::Scene(model, metamodel).build();
  const auto sink = drift::core::emit::SinkFactory::of("json", false);  // the technology found by its name (DS-398)
  drift::ds::format::DescriptionFactory::scene(scene)->describe(*sink);
  const std::string written = sink->result();
  EXPECT_EQ(nlohmann::json::parse(written)["nodes"].size(), scene.nodes.size());
  EXPECT_NE(written.find("hola@core::Greeter"), std::string::npos);
  const auto formats = drift::ds::format::FormatFactory::scene();  // the pages and the tables, found by their name
  ASSERT_EQ(formats.size(), 4u);
  EXPECT_NE(formats.at("html")->write(scene, {}, *sink).find("<html"), std::string::npos);
  EXPECT_NE(formats.at("report")->write(scene, {}, *sink).find("<html"), std::string::npos);  // DS-197
  EXPECT_EQ(formats.at("csv")->write(scene, {}, *sink).rfind("id,kind,", 0), 0u);             // DS-195
  EXPECT_EQ(formats.at("md")->write(scene, {}, *sink).rfind("| id | kind |", 0), 0u);
}

TEST_F(TestSceneFormatsOfADesign, ThePageOfTheDesignIsAFrameCarryingItWholeWhenAskedToEmbed) {
  drift::core::emit::JsonSink sink(false, true);  // lent as a door lends it, checked (DS-397)
  drift::core::format::FormatOptions options;
  options.title = "hola";
  options.embed = true;
  options.height = 300;
  const std::string frame =
      drift::ds::format::FormatFactory::scene().at("html")->write(drift::ds::scene::Scene(model, metamodel).build(), options, sink);
  EXPECT_EQ(frame.rfind("<iframe", 0), 0u);
  EXPECT_NE(frame.find("height:300px"), std::string::npos);
  EXPECT_NE(frame.find("srcdoc=\""), std::string::npos);
}

/// A diagram the design declares, in each of its five formats: three descriptions and two drawings, see-design's, drawn
/// through render (DS-398, DS-458, DS-474).
class TestDiagramFormatsOfADesign : public TestFormatsOfADesign {};

// @verifies VER-00116-2
TEST_F(TestDiagramFormatsOfADesign, EveryFormatFoundByItsNameDrawsTheDiagramTheDesignDeclares) {
  // the pages and the tables alone are writers: the drawings are see-design's (DS-474, DS-195)
  ASSERT_EQ(drift::ds::format::FormatFactory::scene().size(), 4u);
  const drift::ds::api::Workspace workspace = drift::ds::api::Workspace::madeFor(metamodel, files);
  std::set<std::string> drawn;
  for (const char* format : {"cells", "ir", "layout", "svg", "text"}) {
    // the engine draws the format it is asked for, as the workspace draws it, never a text drawing instead (DS-453)
    const std::string drawing = workspace.render("CL_Hola", format, 120);
    EXPECT_FALSE(drawing.empty()) << format;
    EXPECT_EQ(drift::ds::api::Api(metamodel).render(files, "CL_Hola", format, 120), drawing) << format;
    EXPECT_EQ(drift::ds::api::Api(metamodel).render(files, "NoSuchDiagram", format, 120), "") << format;
    drawn.insert(drawing);
  }
  EXPECT_EQ(drawn.size(), 5u);  // five documents, none of them another's
}

// @verifies VER-00116-2
TEST_F(TestDiagramFormatsOfADesign, EachDrawingFormatDrawsTheSameDiagramItsIrDescribes) {
  const std::string text = drift::ds::api::Api(metamodel).render(files, "CL_Hola", "ir", 0);
  const auto ir = nlohmann::json::parse(text);
  ASSERT_FALSE(ir["nodes"].empty());
  const drift::core::render::IrDocument diagram = drift::core::render::IrDocument::parse(text);  // read once, as a door reads an IR file
  const std::string svg = drift::core::render::Svg(theme(), look().notation()).render(diagram, 0);
  EXPECT_NE(svg.find("<svg"), std::string::npos);
  EXPECT_NE(svg.find("Greeter"), std::string::npos);
  const std::string drawn = drift::core::render::Text(theme(), look().notation()).render(diagram, false, 0);
  EXPECT_NE(drawn.find("Greeter"), std::string::npos);
  EXPECT_EQ(svg, drift::ds::api::Api(metamodel).render(files, "CL_Hola", "svg", 0));  // what ds render writes
  EXPECT_EQ(drawn, drift::ds::api::Api(metamodel).render(files, "CL_Hola", "text", 0));
}

/// The answers of a query and the report of a check on the design, each described once into the sink of the
/// technology named: text or JSON (DS-399).
class TestTextFormatsOfADesign : public TestFormatsOfADesign {};

// @verifies VER-00117-3
TEST_F(TestTextFormatsOfADesign, TheAnswersOfAQueryAreWrittenAsTextOrJsonByName) {
  const auto answers = drift::ds::query::Query(model, metamodel).ask("entities", "hola@core");
  ASSERT_FALSE(answers.empty());
  const auto description = drift::ds::format::DescriptionFactory::answers(answers);
  const auto sink = drift::core::emit::SinkFactory::of("json", false);  // the technology found by its name (DS-398)
  description->describe(*sink);
  const auto json = nlohmann::json::parse(sink->result());
  ASSERT_EQ(json.size(), answers.size());
  EXPECT_EQ(json[0]["id"], answers[0].id);
  const auto text = drift::core::emit::SinkFactory::of("text", false);
  description->describe(*text);
  const std::string written = text->result();
  EXPECT_EQ(static_cast<std::size_t>(std::count(written.begin(), written.end(), '\n')), answers.size());  // a line each
  for (const auto& a : answers) EXPECT_NE(written.find(a.kind + "  " + a.id), std::string::npos) << a.id;
}

// @verifies VER-00117-3
TEST_F(TestTextFormatsOfADesign, TheReportOfTheCheckIsBuiltOnceAndReadsTheSameAsTextAndAsJson) {
  const drift::ds::check::Report report = drift::ds::check::Report::of(model, metamodel);
  EXPECT_GT(report.entities, 0);
  EXPECT_EQ(report.errors, 0);
  const auto description = drift::ds::format::DescriptionFactory::report(report, "examples/hola");
  const auto sink = drift::core::emit::SinkFactory::of("json", false);
  description->describe(*sink);
  const auto json = nlohmann::json::parse(sink->result());
  EXPECT_EQ(json["entities"], report.entities);
  EXPECT_EQ(json["relations"], report.relations);
  EXPECT_EQ(json["findings"].size(), report.findings.size());
  const auto text = drift::core::emit::SinkFactory::of("text", false);
  description->describe(*text);
  const std::string written = text->result();
  EXPECT_NE(written.find(std::to_string(report.entities) + " entities"), std::string::npos) << written;
  EXPECT_NE(written.find(std::to_string(report.relations) + " relations"), std::string::npos) << written;
  EXPECT_EQ(json, nlohmann::json::parse(drift::ds::api::Api(metamodel).check(files)));  // what ds check prints
}

}  // namespace
