// @verifies VER-00225-1
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "DesignRules.hpp"

namespace {

/// The principles of format, as rules of ds's design (DS-398): the design of ds keeps every one, and the same design
/// with one deliberate violation written into it is told which rule it breaks.
class TestFormatPrinciples : public ::testing::Test {
 protected:
  using Edit = drift::ds::test::DesignRules::Edit;
  static std::vector<std::string> broken(const std::vector<Edit>& edits) { return drift::ds::test::DesignRules::broken(edits); }
  static bool has(const std::vector<std::string>& rules, const std::string& rule) { return drift::ds::test::DesignRules::has(rules, rule); }

  const std::string readsNoModel = "driftspec@drift@ds::format::formats-read-no-model";
  const std::string siblings = "driftspec@drift@ds::format::no-format-uses-another";
  const std::string commonAlone = "driftspec@drift@ds::format::common-classes-know-no-format";
  const std::string noTechnology = "driftspec@drift@ds::format::descriptions-know-no-technology";
  const std::string descriptionsByFactory = "driftspec@drift@ds::format::descriptions-are-named-by-their-factory";
  const std::string writersByFactory = "driftspec@drift@ds::format::writers-are-named-by-their-factory";
  const std::string inClasses = "driftspec@drift@ds::format::format-operations-belong-to-classes";
};

TEST_F(TestFormatPrinciples, TheDesignOfDsKeepsTheRulesOfFormat) {
  const std::vector<std::string> rules = broken({});
  for (const std::string& rule : {readsNoModel, siblings, commonAlone, noTechnology, descriptionsByFactory, writersByFactory, inClasses})
    EXPECT_FALSE(has(rules, rule)) << rule;
}

TEST_F(TestFormatPrinciples, ADescriptionThatNamesTheJsonSinkIsTold) {
  const std::vector<std::string> rules =
      broken({{"ds/format.ds", "    class ReportDescription : driftcore@drift@core::format::ADescription {",
               "      + dump(out_sink: driftcore@drift@core::emit::JsonSink) -> void\n"}});
  EXPECT_TRUE(has(rules, noTechnology));
}

TEST_F(TestFormatPrinciples, ADescriptionThatMakesItsOwnSinkIsTold) {
  // the factory of the sinks is no sink, so only format's rule tells it: a description is lent its sink
  const std::vector<std::string> rules =
      broken({{"ds/format.ds", "    class AnswersDescription : driftcore@drift@core::format::ADescription {",
               "      - owns factory_: driftcore@drift@core::emit::SinkFactory\n"}});
  EXPECT_TRUE(has(rules, noTechnology));
  EXPECT_FALSE(has(rules, "driftspec@drift@ds::sinks-are-reached-through-their-interface"));
}

TEST_F(TestFormatPrinciples, ADoorThatNamesADescriptionIsTold) {
  // a verb of the command line that names the report's description is told by format's rule (DS-409)
  const std::vector<std::string> rules =
      broken({{"ds/app.ds", "    sequence CheckCommand::run {", "      local described: format::ReportDescription\n"}});
  EXPECT_TRUE(has(rules, descriptionsByFactory));
  EXPECT_FALSE(has(rules, writersByFactory));
}

TEST_F(TestFormatPrinciples, AnotherFactoryThatNamesADescriptionIsTold) {
  // every factory is exempt from the convention of the families by its name (DS-451); a description has one factory
  const std::vector<std::string> rules =
      broken({{"ds/query.ds", "    sequence QueryFactory::of {", "      local described: format::ReportDescription\n"}});
  EXPECT_TRUE(has(rules, descriptionsByFactory));
  EXPECT_FALSE(has(rules, "driftspec@drift@ds::families-are-reached-through-their-interface"));
}

TEST_F(TestFormatPrinciples, AClassThatNamesAWriterIsTold) {
  const std::vector<std::string> api = broken({{"ds/api.ds", "    class Workspace {", "      - owns page_: format::ReportPage\n"}});
  EXPECT_TRUE(has(api, writersByFactory));
  const std::vector<std::string> app =
      broken({{"ds/app.ds", "    sequence RenderCommand::run {", "      local page: format::ReportPage\n"}});
  EXPECT_TRUE(has(app, writersByFactory));
  EXPECT_FALSE(has(app, descriptionsByFactory));
}

TEST_F(TestFormatPrinciples, AFunctionInFormatIsTold) {
  const std::vector<std::string> rules =
      broken({{"ds/format.ds", "  module format {", "    function pack(text: std::string) -> std::string\n"}});
  EXPECT_TRUE(has(rules, inClasses));
}

TEST_F(TestFormatPrinciples, ADescriptionThatUsesAnotherIsTold) {
  const std::vector<std::string> rules =
      broken({{"ds/format.ds", "    class CellsDescription : driftcore@drift@core::format::ADescription {",
               "      - owns layout_: LayoutDescription\n"}});
  EXPECT_TRUE(has(rules, siblings));
  EXPECT_TRUE(has(rules, descriptionsByFactory));
}

TEST_F(TestFormatPrinciples, AWriterThatReadsTheModelIsTold) {
  const std::vector<std::string> rules =
      broken({{"ds/format.ds", "    class ReportPage : driftcore@drift@core::format::IFormat<driftcore@drift@core::scene::SceneDocument> {",
               "      + read(model: model::Model) -> void\n"}});
  EXPECT_TRUE(has(rules, readsNoModel));
  const std::vector<std::string> shared =
      broken({{"driftcore:ds/format.ds", "      class Packing {", "        - owns page_: driftspec@drift@ds::format::ReportPage\n"}});
  EXPECT_TRUE(has(shared, commonAlone));
}

}  // namespace
