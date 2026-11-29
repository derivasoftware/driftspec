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

/// The principles of emit, as rules of ds's design (DS-397): the design of ds keeps every one, and the same design
/// with one deliberate violation written into it is told which rule it breaks.
class TestEmitPrinciples : public ::testing::Test {
 protected:
  /// A line to write into one file of ds's design, after the line that starts with `after`.
  struct Edit {
    std::string file;   ///< the file's path under design/, as ds/emit.ds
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

  const std::string throughInterface = "driftspec@drift@ds::sinks-are-reached-through-their-interface";
  const std::string emitAlone = "driftspec@drift@ds::emit-depends-on-no-engine-module";
  const std::string verbatimOnce = "driftspec@drift@ds::a-verbatim-text-is-handed-once";
};

TEST_F(TestEmitPrinciples, TheDesignOfDsKeepsTheRulesOfEmit) {
  const std::vector<std::string> rules = broken({});
  for (const std::string& rule : {throughInterface, emitAlone, verbatimOnce}) EXPECT_FALSE(has(rules, rule)) << rule;
}

/// A verbatim text is the whole of its document (DS-474): a description that hands its sink two of them is told by the
/// rule, as the sink refuses the second when it runs; one, as see-design hands a drawing, is not.
TEST_F(TestEmitPrinciples, ADescriptionThatHandsTwoVerbatimTextsIsTold) {
  const std::vector<std::string> twice =
      broken({{"ds/format.ds", "  module format {",
               "    sequence SceneDescription::say {\n      -> out_sink.verbatim(drawing)\n      -> out_sink.verbatim(again)\n    }\n"}});
  EXPECT_TRUE(has(twice, verbatimOnce));
  const std::vector<std::string> once =
      broken({{"ds/format.ds", "  module format {", "    sequence SceneDescription::say {\n      -> out_sink.verbatim(drawing)\n    }\n"}});
  EXPECT_FALSE(has(once, verbatimOnce));
}

TEST_F(TestEmitPrinciples, AFormatLentTheJsonSinkIsTold) {
  const std::vector<std::string> rules =
      broken({{"ds/format.ds", "    class SceneDescription : driftcore@drift@core::format::ADescription {",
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

TEST_F(TestEmitPrinciples, ASinkThatKnowsTheModelIsTold) {
  const std::vector<std::string> rules =
      broken({{"ds/emit.ds", "        class JsonSink : ISink {", "          - refs model_: driftspec@drift@ds::model::Model\n"}});
  EXPECT_TRUE(has(rules, emitAlone));
  EXPECT_FALSE(has(rules, throughInterface));
}

}  // namespace
