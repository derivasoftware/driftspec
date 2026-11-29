#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// The principles of format, as rules of ds's design (DS-398): the design of ds keeps every one, and the same design
/// with one deliberate violation written into it is told which rule it breaks.
class TestFormatPrinciples : public ::testing::Test {
 protected:
  /// A line to write into one file of ds's design, after the line that starts with `after`.
  struct Edit {
    std::string file;   ///< the file's path under design/, as ds/format.ds
    std::string after;  ///< the start of the line it goes after; it must occur once
    std::string line;   ///< what is written, ending in a newline
  };

  /// The rules of ds's design that a model breaks: the rule's identity, once per finding.
  static std::vector<std::string> broken(const std::vector<Edit>& edits) {
    const drift::ds::model::Metamodel metamodel;
    drift::ds::model::Model model{metamodel};
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (auto file : parser.parseDirectory(std::string(DRIFTSPEC_SOURCE_DIR) + "/design")) {
      for (const Edit& edit : edits) {
        const std::string suffix = "/design/" + edit.file;
        if (file.path.size() < suffix.size() || file.path.compare(file.path.size() - suffix.size(), suffix.size(), suffix) != 0) continue;
        const std::size_t at = file.text.find("\n" + edit.after);
        EXPECT_NE(at, std::string::npos) << edit.after;
        EXPECT_EQ(file.text.find("\n" + edit.after, at + 1), std::string::npos) << edit.after << " occurs twice";
        const std::size_t end = file.text.find('\n', at + 1) + 1;
        file = parser.parseText(file.path, file.text.substr(0, end) + edit.line + file.text.substr(end));
      }
      binder.bind(file);
    }
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    std::vector<std::string> out;
    for (const auto& f : model.findings())
      if (f.code == "E-RULE-BROKEN") out.push_back(f.message.substr(0, f.message.find(' ')));
    return out;
  }
  static bool has(const std::vector<std::string>& rules, const std::string& rule) {
    for (const auto& r : rules)
      if (r == rule) return true;
    return false;
  }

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
      broken({{"ds/format.ds", "    class SceneDescription : driftcore@drift@core::format::ADescription {",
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
      broken({{"ds/query.ds", "    sequence QueryFactory::of {", "      local described: format::SceneDescription\n"}});
  EXPECT_TRUE(has(rules, descriptionsByFactory));
  EXPECT_FALSE(has(rules, "driftspec@drift@ds::families-are-reached-through-their-interface"));
}

TEST_F(TestFormatPrinciples, AClassThatNamesAWriterIsTold) {
  const std::vector<std::string> api = broken({{"ds/api.ds", "    class Workspace {", "      - owns page_: format::ViewerPage\n"}});
  EXPECT_TRUE(has(api, writersByFactory));
  const std::vector<std::string> app =
      broken({{"ds/app.ds", "    sequence RenderCommand::run {", "      local page: format::ViewerPage\n"}});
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
      broken({{"ds/format.ds", "    class ViewerPage : driftcore@drift@core::format::IFormat<scene::SceneDocument> {",
               "      + read(model: model::Model) -> void\n"}});
  EXPECT_TRUE(has(rules, readsNoModel));
  const std::vector<std::string> shared =
      broken({{"ds/format.ds", "          class Packing {", "            - owns page_: driftspec@drift@ds::format::ViewerPage\n"}});
  EXPECT_TRUE(has(shared, commonAlone));
}

}  // namespace
