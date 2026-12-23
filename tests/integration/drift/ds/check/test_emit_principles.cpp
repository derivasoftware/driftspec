// @verifies VER-00223-1
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "DesignRules.hpp"

namespace {

/// The principles of emit, as rules of ds's design (DS-397): the design of ds keeps every one, and the same design
/// with one deliberate violation written into it is told which rule it breaks.
class TestEmitPrinciples : public ::testing::Test {
 protected:
  using Edit = drift::ds::test::DesignRules::Edit;
  static std::vector<std::string> broken(const std::vector<Edit>& edits) { return drift::ds::test::DesignRules::broken(edits); }
  static bool has(const std::vector<std::string>& rules, const std::string& rule) { return drift::ds::test::DesignRules::has(rules, rule); }

  const std::string throughInterface = "driftspec@drift@ds::sinks-are-reached-through-their-interface";
  const std::string emitAlone = "driftspec@drift@ds::emit-depends-on-no-engine-module";
  const std::string verbatimOnce = "driftspec@drift@ds::a-verbatim-text-is-handed-once";
};

// @verifies VER-00223-1
// @verifies VER-00224-1
// @verifies VER-00321-1
TEST_F(TestEmitPrinciples, TheDesignOfDsKeepsTheRulesOfEmit) {
  const std::vector<std::string> rules = broken({});
  for (const std::string& rule : {throughInterface, emitAlone, verbatimOnce}) EXPECT_FALSE(has(rules, rule)) << rule;
}

/// A verbatim text is the whole of its document (DS-474): a description that hands its sink two of them is told by the
/// rule, as the sink refuses the second when it runs; one, as see-design hands a drawing, is not.
// @verifies VER-00321-1
TEST_F(TestEmitPrinciples, ADescriptionThatHandsTwoVerbatimTextsIsTold) {
  const std::vector<std::string> twice =
      broken({{"ds/format.ds", "  module format {",
               "    sequence ReportDescription::say {\n      -> out_sink.verbatim(drawing)\n      -> out_sink.verbatim(again)\n    }\n"}});
  EXPECT_TRUE(has(twice, verbatimOnce));
  const std::vector<std::string> once = broken(
      {{"ds/format.ds", "  module format {", "    sequence ReportDescription::say {\n      -> out_sink.verbatim(drawing)\n    }\n"}});
  EXPECT_FALSE(has(once, verbatimOnce));
}

TEST_F(TestEmitPrinciples, AFormatLentTheJsonSinkIsTold) {
  const std::vector<std::string> rules =
      broken({{"ds/format.ds", "    class ReportDescription : driftcore@drift@core::format::ADescription {",
               "      + dump(out_sink: driftcore@drift@core::emit::JsonSink) -> void\n"}});
  EXPECT_TRUE(has(rules, throughInterface));
}

TEST_F(TestEmitPrinciples, AnExporterThatHoldsTheJsonSinkIsTold) {
  const std::vector<std::string> rules =
      broken({{"ds/exporter.ds", "    class JsonExport {", "      - owns sink_: driftcore@drift@core::emit::JsonSink\n"}});
  EXPECT_TRUE(has(rules, throughInterface));
}

TEST_F(TestEmitPrinciples, ABehaviourOfTheRenderThatBuildsTheJsonSinkIsTold) {
  const std::vector<std::string> rules =
      broken({{"ds/render.ds", "    sequence IrExport::document {", "      local sink: driftcore@drift@core::emit::JsonSink\n"}});
  EXPECT_TRUE(has(rules, throughInterface));
}

TEST_F(TestEmitPrinciples, ADoorThatBuildsTheJsonSinkIsTold) {
  // the api and the command line ask SinkFactory for the sink and hold an ISink: a member of the api lent the JsonSink,
  // or a verb of the command line whose behaviour builds it, is told
  const std::vector<std::string> api =
      broken({{"ds/api.ds", "    class Workspace {", "      - lend(out_sink: driftcore@drift@core::emit::JsonSink) -> void\n"}});
  EXPECT_TRUE(has(api, throughInterface));
  const std::vector<std::string> app =
      broken({{"ds/app.ds", "    sequence CheckCommand::run {", "      local json: driftcore@drift@core::emit::JsonSink\n"}});
  EXPECT_TRUE(has(app, throughInterface));
}

// @verifies VER-00224-1
TEST_F(TestEmitPrinciples, ASinkThatKnowsTheModelIsTold) {
  const std::vector<std::string> rules =
      broken({{"driftcore:ds/emit.ds", "    class JsonSink : ISink {", "      - refs model_: driftspec@drift@ds::model::Model\n"}});
  EXPECT_TRUE(has(rules, emitAlone));
  EXPECT_FALSE(has(rules, throughInterface));
}

}  // namespace
